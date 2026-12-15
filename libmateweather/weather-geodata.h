/* SPDX-License-Identifier: GPL-2.0-or-later */

#ifndef WEATHER_GEODATA_H
#define WEATHER_GEODATA_H

#include <glib.h>

G_BEGIN_DECLS

typedef struct {
    gchar *name;
    gchar *region;
    gchar *country;
    gchar *country_code;
    gchar *postal_code;
    gdouble latitude;
    gdouble longitude;
} WeatherGeoResult;

void weather_geo_result_free (WeatherGeoResult *result);

GPtrArray *weather_geo_search (
    const gchar *database,
    const gchar *query,
    const gchar *country_code,
    GError **error);

G_END_DECLS

#endif
