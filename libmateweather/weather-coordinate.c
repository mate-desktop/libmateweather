/*
 * Coordinate-based weather provider.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "config.h"
#include <json-glib/json-glib.h>

#define MATEWEATHER_I_KNOW_THIS_IS_UNSTABLE
#include "weather.h"
#include "weather-priv.h"

static gboolean
read_number (JsonObject *object, const gchar *name,
             gdouble *value)
{
    JsonNode *node;

    if (!object || !json_object_has_member (object, name))
        return FALSE;

    node = json_object_get_member (object, name);

    if (!JSON_NODE_HOLDS_VALUE (node))
        return FALSE;

    if (json_node_get_value_type (node) != G_TYPE_DOUBLE &&
        json_node_get_value_type (node) != G_TYPE_INT64)
        return FALSE;

    *value = json_node_get_double (node);
    return isfinite (*value);
}

static JsonObject *
read_object (JsonObject *object, const gchar *name)
{
    JsonNode *node;

    if (!object || !json_object_has_member (object, name))
        return NULL;

    node = json_object_get_member (object, name);

    return JSON_NODE_HOLDS_OBJECT (node)
        ? json_node_get_object (node) : NULL;
}

gboolean
coordinate_parse (WeatherInfo *info, const gchar *body,
                  gssize length)
{
    JsonParser *parser = json_parser_new ();
    JsonNode *root, *node;
    JsonObject *properties, *point, *data, *instant, *details;
    JsonArray *series;
    gdouble temp, humidity, wind, pressure, gamma;
    gboolean success = FALSE;

    if (!json_parser_load_from_data (parser, body, length, NULL))
        goto done;

    root = json_parser_get_root (parser);

    if (!root || !JSON_NODE_HOLDS_OBJECT (root))
        goto done;

    properties = read_object (json_node_get_object (root),
                              "properties");

    if (!properties ||
        !json_object_has_member (properties, "timeseries"))
        goto done;

    node = json_object_get_member (properties, "timeseries");

    if (!JSON_NODE_HOLDS_ARRAY (node))
        goto done;

    series = json_node_get_array (node);

    if (!json_array_get_length (series))
        goto done;

    node = json_array_get_element (series, 0);

    if (!JSON_NODE_HOLDS_OBJECT (node))
        goto done;

    point = json_node_get_object (node);
    data = read_object (point, "data");
    instant = read_object (data, "instant");
    details = read_object (instant, "details");

    if (!read_number (details, "air_temperature", &temp) ||
        temp < -100.0 || temp > 70.0)
        goto done;

    info->temp = TEMP_C_TO_F (temp);
    info->dew = -1000.0;
    info->windspeed = -1.0;
    info->pressure = -1.0;

    if (read_number (details, "relative_humidity", &humidity) &&
        humidity > 0.0 && humidity <= 100.0) {
        gamma = log (humidity / 100.0) +
                (17.62 * temp) / (243.12 + temp);
        info->dew = TEMP_C_TO_F (
            (243.12 * gamma) / (17.62 - gamma));
    }

    if (read_number (details, "wind_speed", &wind) &&
        wind >= 0.0)
        info->windspeed = WINDSPEED_MS_TO_KNOTS (wind);

    if (read_number (details, "air_pressure_at_sea_level",
                     &pressure) && pressure > 0.0)
        info->pressure = PRESSURE_MBAR_TO_INCH (pressure);


    info->wind = WIND_INVALID;
    info->sky = SKY_INVALID;
    info->update = 0;

    gdouble direction, clouds;

    if (read_number (details, "wind_from_direction",
                     &direction) &&
        direction >= 0.0 && direction <= 360.0) {
        info->wind = WIND_N +
            ((gint) floor ((direction + 11.25) / 22.5) % 16);
    }

    if (read_number (details, "cloud_area_fraction",
                     &clouds) &&
        clouds >= 0.0 && clouds <= 100.0) {
        if (clouds < 6.25)
            info->sky = SKY_CLEAR;
        else if (clouds < 31.25)
            info->sky = SKY_FEW;
        else if (clouds < 56.25)
            info->sky = SKY_SCATTERED;
        else if (clouds < 93.75)
            info->sky = SKY_BROKEN;
        else
            info->sky = SKY_OVERCAST;
    }

    if (json_object_has_member (point, "time")) {
        JsonNode *stamp = json_object_get_member (point, "time");

        if (JSON_NODE_HOLDS_VALUE (stamp) &&
            json_node_get_value_type (stamp) == G_TYPE_STRING) {
            GDateTime *dt = g_date_time_new_from_iso8601 (
                json_node_get_string (stamp), NULL);

            if (dt) {
                info->update = g_date_time_to_unix (dt);
                g_date_time_unref (dt);
            }
        }
    }

    success = TRUE;

done:
    g_object_unref (parser);
    return success;
}

typedef struct {
    WeatherInfo *info;
    GCancellable *cancellable;
    SoupMessage *message;
    GInputStream *stream;
    GByteArray *body;
    GBytes *cached_body;
    gchar *url;
} CoordinateRequest;

static void
coordinate_complete (CoordinateRequest *request,
                     gboolean success,
                     gboolean network_error)
{
    WeatherInfo *info = request->info;

    if (info) {
        info->coordinate_request = NULL;
        info->valid = success;
        info->network_error = network_error;
    }

    g_clear_object (&request->stream);
    g_clear_object (&request->message);
    g_clear_object (&request->cancellable);
    g_clear_pointer (&request->cached_body, g_bytes_unref);
    g_free (request->url);
    g_byte_array_unref (request->body);
    g_free (request);

    if (info)
        request_done (info, success);
}

static gboolean coordinate_cache_load (
    const gchar *url, GBytes **body,
    gint64 *expires, gchar **modified);

static gboolean coordinate_cache_store (
    const gchar *url, const gchar *body,
    gsize length, gint64 expires,
    const gchar *modified);

static void
coordinate_save_response (CoordinateRequest *request)
{
    SoupMessageHeaders *headers;
    const gchar *expires_header;
    const gchar *modified;
    SoupDate *date;
    gchar *url;
    gint64 expires;

    headers = request->message->response_headers;

    expires_header = soup_message_headers_get_one (
        headers, "Expires");

    if (!expires_header)
        return;

    date = soup_date_new_from_string (expires_header);

    if (!date)
        return;

    expires = soup_date_to_time_t (date);
    soup_date_free (date);

    modified = soup_message_headers_get_one (
        headers, "Last-Modified");

    url = soup_uri_to_string (
        soup_message_get_uri (request->message), FALSE);

    coordinate_cache_store (
        url,
        (const gchar *) request->body->data,
        request->body->len,
        expires,
        modified);

    g_free (url);
}

static gboolean
coordinate_use_cached (gpointer data)
{
    CoordinateRequest *request = data;
    gboolean success = FALSE;
    gsize length;
    const gchar *body;

    if (request->info && request->cached_body) {
        body = g_bytes_get_data (
            request->cached_body, &length);

        success = coordinate_parse (
            request->info, body, length);
    }

    coordinate_complete (request, success, FALSE);
    return G_SOURCE_REMOVE;
}

static void coordinate_read_next (CoordinateRequest *request);

static void
coordinate_read_finish (GObject *source,
                        GAsyncResult *result,
                        gpointer data)
{
    CoordinateRequest *request = data;
    GError *error = NULL;
    GBytes *bytes;
    gsize length;
    gconstpointer buffer;

    bytes = g_input_stream_read_bytes_finish (
        G_INPUT_STREAM (source), result, &error);

    if (!bytes || !request->info) {
        g_clear_pointer (&bytes, g_bytes_unref);
        g_clear_error (&error);
        coordinate_complete (request, FALSE, TRUE);
        return;
    }

    buffer = g_bytes_get_data (bytes, &length);

    if (length == 0) {
        gboolean success = coordinate_parse (
            request->info,
            (const gchar *) request->body->data,
            request->body->len);

        if (success)
            coordinate_save_response (request);

        g_bytes_unref (bytes);
        coordinate_complete (request, success, FALSE);
        return;
    }

    if (request->body->len + length > 1024 * 1024) {
        g_bytes_unref (bytes);
        coordinate_complete (request, FALSE, FALSE);
        return;
    }

    g_byte_array_append (request->body, buffer, length);
    g_bytes_unref (bytes);
    coordinate_read_next (request);
}

static void
coordinate_read_next (CoordinateRequest *request)
{
    g_input_stream_read_bytes_async (
        request->stream, 8192,
        G_PRIORITY_DEFAULT,
        request->cancellable,
        coordinate_read_finish, request);
}

static void
coordinate_finish (GObject *source,
                   GAsyncResult *result,
                   gpointer data)
{
    CoordinateRequest *request = data;
    GError *error = NULL;

    request->stream = soup_session_send_finish (
        SOUP_SESSION (source), result, &error);

    if (request->info && request->cached_body &&
        request->message->status_code == SOUP_STATUS_NOT_MODIFIED) {
        gsize length;
        const gchar *body = g_bytes_get_data (
            request->cached_body, &length);

        g_byte_array_append (
            request->body, (const guint8 *) body, length);

        g_clear_error (&error);

        if (coordinate_parse (request->info, body, length)) {
            coordinate_save_response (request);
            coordinate_complete (request, TRUE, FALSE);
        } else {
            coordinate_complete (request, FALSE, FALSE);
        }

        return;
    }

    if (!request->stream || !request->info ||
        !SOUP_STATUS_IS_SUCCESSFUL (
            request->message->status_code)) {
        gboolean network_error = error != NULL ||
            SOUP_STATUS_IS_TRANSPORT_ERROR (
                request->message->status_code);

        g_clear_error (&error);
        coordinate_complete (request, FALSE, network_error);
        return;
    }

    coordinate_read_next (request);
}

gboolean
coordinate_start_open (WeatherInfo *info)
{
    WeatherLocation *loc;
    SoupMessage *msg;
    gchar lat[G_ASCII_DTOSTR_BUF_SIZE];
    gchar lon[G_ASCII_DTOSTR_BUF_SIZE];
    gchar *url;
    gdouble latitude, longitude;

    g_return_val_if_fail (info != NULL, FALSE);

    if (info->coordinate_request || info->requests_pending)
        return FALSE;

    loc = info->location;

    if (!loc || !loc->latlon_valid || !info->session)
        return FALSE;

    latitude = loc->latitude * 180.0 / G_PI;
    longitude = loc->longitude * 180.0 / G_PI;

    if (!isfinite (latitude) || !isfinite (longitude) ||
        fabs (latitude) > 90.0 ||
        fabs (longitude) > 180.0)
        return FALSE;

    g_ascii_formatd (lat, sizeof lat, "%.4f", latitude);
    g_ascii_formatd (lon, sizeof lon, "%.4f", longitude);

    url = g_strdup_printf (
        "https://api.met.no/weatherapi/locationforecast/"
        "2.0/compact?lat=%s&lon=%s", lat, lon);

    msg = soup_message_new ("GET", url);
    g_free (url);

    if (!msg)
        return FALSE;

    soup_message_headers_replace (
        msg->request_headers,
        "User-Agent",
        "MATE-Weather-development-test/0.1");

    info->valid = FALSE;
    info->network_error = FALSE;
    info->requests_pending++;

    CoordinateRequest *request = g_new0 (CoordinateRequest, 1);


    request->info = info;
    request->message = msg;
    request->cancellable = g_cancellable_new ();
    request->body = g_byte_array_new ();

    info->coordinate_request = request;

    gint64 expires = 0;
    gchar *modified = NULL;

    request->url = soup_uri_to_string (
        soup_message_get_uri (msg), FALSE);

    if (coordinate_cache_load (
            request->url, &request->cached_body,
            &expires, &modified)) {

        WeatherInfo probe = {0};
        gsize length;
        const gchar *body = g_bytes_get_data (
            request->cached_body, &length);

        if (!coordinate_parse (&probe, body, length)) {
            g_clear_pointer (
                &request->cached_body, g_bytes_unref);
        } else if (expires >
                   g_get_real_time () / G_USEC_PER_SEC) {
            g_free (modified);
            g_idle_add (coordinate_use_cached, request);
            return TRUE;
        } else if (modified) {
            SoupDate *date = soup_date_new_from_string (modified);

            if (date) {
                gchar *header = soup_date_to_string (
                    date, SOUP_DATE_HTTP);

                soup_message_headers_replace (
                    msg->request_headers,
                    "If-Modified-Since", header);

                g_free (header);
                soup_date_free (date);
            }
        }
    }

    g_free (modified);

    soup_session_send_async (
        info->session, msg, request->cancellable,
        coordinate_finish, request);

    return TRUE;
}

void
coordinate_configure_cache (SoupSession *session)
{
    SoupCache *cache;
    gchar *directory;

    g_return_if_fail (SOUP_IS_SESSION (session));

    if (soup_session_get_feature (session, SOUP_TYPE_CACHE))
        return;

    directory = g_build_filename (
        g_get_user_cache_dir (),
        "mateweather", "coordinate", NULL);

    if (g_mkdir_with_parents (directory, 0700) != 0) {
        g_warning ("Unable to create weather cache directory");
        g_free (directory);
        return;
    }

    cache = soup_cache_new (directory, SOUP_CACHE_SINGLE_USER);
    soup_cache_set_max_size (cache, 8 * 1024 * 1024);
    soup_session_add_feature (
        session, SOUP_SESSION_FEATURE (cache));

    soup_cache_load (cache);

    g_object_unref (cache);
    g_free (directory);
}



void
coordinate_abort (WeatherInfo *info)
{
    CoordinateRequest *request = info->coordinate_request;

    if (!request)
        return;

    info->coordinate_request = NULL;
    request->info = NULL;

    if (info->requests_pending > 0)
        info->requests_pending--;

    g_cancellable_cancel (request->cancellable);
}

static gchar *
coordinate_cache_path (const gchar *url)
{
    gchar *directory;
    gchar *key;
    gchar *path;

    directory = g_build_filename (
        g_get_user_cache_dir (),
        "mateweather", "locationforecast", NULL);

    if (g_mkdir_with_parents (directory, 0700) != 0) {
        g_free (directory);
        return NULL;
    }

    key = g_compute_checksum_for_string (
        G_CHECKSUM_SHA256, url, -1);

    path = g_build_filename (directory, key, NULL);

    g_free (key);
    g_free (directory);

    return path;
}

static gboolean
coordinate_cache_store (const gchar *url,
                        const gchar *body,
                        gsize length,
                        gint64 expires,
                        const gchar *modified)
{
    GKeyFile *file;
    gchar *path;
    gchar *encoded;
    gchar *contents;
    gsize size;
    gboolean success;

    path = coordinate_cache_path (url);

    if (!path)
        return FALSE;

    file = g_key_file_new ();
    encoded = g_base64_encode (
        (const guchar *) body, length);

    g_key_file_set_string (
        file, "Weather", "URL", url);

    g_key_file_set_string (
        file, "Weather", "Body", encoded);

    g_key_file_set_int64 (
        file, "Weather", "Expires", expires);

    if (modified)
        g_key_file_set_string (
            file, "Weather", "LastModified", modified);

    contents = g_key_file_to_data (file, &size, NULL);

    success = g_file_set_contents_full (
        path, contents, size,
        G_FILE_SET_CONTENTS_CONSISTENT,
        0600, NULL);

    g_free (contents);
    g_free (encoded);
    g_free (path);
    g_key_file_unref (file);

    return success;
}

static gboolean
coordinate_cache_load (const gchar *url,
                       GBytes **body,
                       gint64 *expires,
                       gchar **modified)
{
    GKeyFile *file;
    gchar *path;
    gchar *stored_url = NULL;
    gchar *encoded = NULL;
    gchar *contents = NULL;
    guchar *decoded = NULL;
    gsize size = 0, length = 0;
    gboolean success = FALSE;
    GError *error = NULL;

    *body = NULL;
    *expires = 0;
    *modified = NULL;

    path = coordinate_cache_path (url);

    if (!path)
        return FALSE;

    file = g_key_file_new ();

    if (!g_file_get_contents (
            path, &contents, &size, NULL))
        goto done;

    if (size > 2 * 1024 * 1024)
        goto done;

    if (!g_key_file_load_from_data (
            file, contents, size,
            G_KEY_FILE_NONE, NULL))
        goto done;

    stored_url = g_key_file_get_string (
        file, "Weather", "URL", NULL);

    if (g_strcmp0 (stored_url, url) != 0)
        goto done;

    encoded = g_key_file_get_string (
        file, "Weather", "Body", NULL);

    if (!encoded)
        goto done;

    decoded = g_base64_decode (encoded, &length);

    if (!length || length > 1024 * 1024)
        goto done;

    *expires = g_key_file_get_int64 (
        file, "Weather", "Expires", &error);

    if (error)
        goto done;

    *modified = g_key_file_get_string (
        file, "Weather", "LastModified", NULL);

    *body = g_bytes_new_take (decoded, length);
    decoded = NULL;
    success = TRUE;

done:
    g_clear_error (&error);
    g_free (decoded);
    g_free (encoded);
    g_free (stored_url);
    g_free (contents);
    g_free (path);
    g_key_file_unref (file);

    return success;
}
