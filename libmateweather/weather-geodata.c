/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "weather-geodata.h"
#include <sqlite3.h>
#include <math.h>

void
weather_geo_result_free (WeatherGeoResult *result)
{
    if (!result)
        return;

    g_free (result->name);
    g_free (result->region);
    g_free (result->country);
    g_free (result->country_code);
    g_free (result->postal_code);
    g_free (result);
}

static gchar *
normalize_query (const gchar *query)
{
    gchar *folded = g_utf8_casefold (query, -1);
    gchar *normalized = g_utf8_normalize (
        folded, -1, G_NORMALIZE_NFKD);

    GString *output = g_string_new (NULL);

    for (const gchar *p = normalized;
         p && *p; p = g_utf8_next_char (p)) {
        gunichar c = g_utf8_get_char (p);

        if (!g_unichar_combining_class (c))
            g_string_append_unichar (output, c);
    }

    g_free (folded);
    g_free (normalized);

    return g_strstrip (g_string_free (output, FALSE));
}

static gchar *
normalize_postal_code (const gchar *query)
{
    GString *output = g_string_new (NULL);

    for (const gchar *p = query; *p; p++) {
        if (*p != ' ' && *p != '-')
            g_string_append_c (output, *p);
    }

    return g_string_free (output, FALSE);
}

GPtrArray *
weather_geo_search (const gchar *database,
                    const gchar *query,
                    const gchar *country_code,
                    GError **error)
{
    sqlite3 *db = NULL;
    sqlite3_stmt *stmt = NULL;
    GPtrArray *results = NULL;
    gchar *name = NULL;
    gchar *postal = NULL;
    gchar *country = NULL;
    gint rc;

    const gchar *sql =
        "SELECT name, region, country, country_code, "
        "postal_code, latitude, longitude FROM ("
        "SELECT name, region, country, country_code, "
        "postal_code, latitude, longitude, "
        "population AS priority "
        "FROM location_search "
        "WHERE search_name = ?1 "
        "AND (?3 = '' OR country_code = ?3) "
        "UNION ALL "
        "SELECT p.name, p.region, "
        "COALESCE(c.name,p.country), p.country, "
        "p.postal_code, p.latitude, p.longitude, "
        "1000000000 AS priority "
        "FROM postal_codes p "
        "LEFT JOIN countries c ON c.code = p.country "
        "WHERE (p.search_code = ?2 "
        "OR p.name = ?4 COLLATE NOCASE) "
        "AND (?3 = '' OR p.country = ?3)"
        ") ORDER BY priority DESC, country, region "
        "LIMIT 100";

    g_return_val_if_fail (database != NULL, NULL);
    g_return_val_if_fail (query != NULL, NULL);

    if (!g_utf8_validate (query, -1, NULL)) {
        g_set_error_literal (error,
            G_FILE_ERROR, G_FILE_ERROR_INVAL,
            "Invalid UTF-8 search query");
        return NULL;
    }

    name = normalize_query (query);
    postal = normalize_postal_code (name);
    country = g_ascii_strup (
        country_code ? country_code : "", -1);

    results = g_ptr_array_new_with_free_func (
        (GDestroyNotify) weather_geo_result_free);

    if (!*name)
        goto done;

    rc = sqlite3_open_v2 (
        database, &db, SQLITE_OPEN_READONLY, NULL);

    if (rc != SQLITE_OK)
        goto failed;

    rc = sqlite3_prepare_v2 (db, sql, -1, &stmt, NULL);

    if (rc != SQLITE_OK)
        goto failed;

    sqlite3_bind_text (stmt, 1, name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text (stmt, 2, postal, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text (stmt, 3, country, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text (stmt, 4, query, -1, SQLITE_TRANSIENT);

    while ((rc = sqlite3_step (stmt)) == SQLITE_ROW) {
        WeatherGeoResult *r = g_new0 (WeatherGeoResult, 1);

        r->name = g_strdup ((const gchar *)
            sqlite3_column_text (stmt, 0));
        r->region = g_strdup ((const gchar *)
            sqlite3_column_text (stmt, 1));
        r->country = g_strdup ((const gchar *)
            sqlite3_column_text (stmt, 2));
        r->country_code = g_strdup ((const gchar *)
            sqlite3_column_text (stmt, 3));
        r->postal_code = g_strdup ((const gchar *)
            sqlite3_column_text (stmt, 4));

        r->latitude = sqlite3_column_double (stmt, 5);
        r->longitude = sqlite3_column_double (stmt, 6);

        if (isfinite (r->latitude) &&
            isfinite (r->longitude) &&
            r->latitude >= -90 &&
            r->latitude <= 90 &&
            r->longitude >= -180 &&
            r->longitude <= 180)
            g_ptr_array_add (results, r);
        else
            weather_geo_result_free (r);
    }

    if (rc != SQLITE_DONE)
        goto failed;

    goto done;

failed:
    g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
        "Geographical search failed: %s",
        db ? sqlite3_errmsg (db) : "Database unavailable");

    g_ptr_array_unref (results);
    results = NULL;

done:
    sqlite3_finalize (stmt);
    if (db)
        sqlite3_close (db);

    g_free (name);
    g_free (postal);
    g_free (country);

    return results;
}
