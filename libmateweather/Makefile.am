lib_LTLIBRARIES = libmateweather.la

noinst_PROGRAMS = test_metar test_locations test_sun_moon test_libmateweather

TESTS = test_libmateweather

AM_CPPFLAGS = 			\
	$(GTK_CFLAGS)		\
	-I$(top_srcdir)		\
	-I$(srcdir)

AM_CFLAGS = $(WARN_CFLAGS)

mateweather_old_headers = \
	weather.h mateweather-prefs.h mateweather-xml.h
mateweather_new_headers = \
	mateweather-location.h location-entry.h \
	mateweather-timezone.h timezone-menu.h
libmateweatherincdir = $(includedir)/libmateweather
libmateweatherinc_HEADERS = \
	$(mateweather_old_headers)		\
	$(mateweather_new_headers)		\
	mateweather-enum-types.h

noinst_HEADERS = weather-priv.h

libmateweather_la_SOURCES = \
	weather.c weather.h weather-priv.h \
	weather-geodata.c weather-geodata.h weather-coordinate.c weather-metar.c weather-iwin.c weather-met.c \
	weather-bom.c weather-wx.c \
	weather-sun.c weather-moon.c \
	mateweather-enum-types.c \
	mateweather-prefs.c mateweather-prefs.h \
	mateweather-xml.c mateweather-xml.h \
	mateweather-location.c mateweather-location.h \
	mateweather-timezone.c mateweather-timezone.h \
	location-entry.c location-entry.h \
	timezone-menu.c timezone-menu.h \
	parser.c parser.h

libmateweather_la_CPPFLAGS = \
	$(AM_CPPFLAGS)			\
	$(LIBXML_CFLAGS)		\
	$(SQLITE_CFLAGS) $(JSON_GLIB_CFLAGS) $(LIBSOUP_CFLAGS)		\
	$(GIO_CFLAGS)			\
	-DG_LOG_DOMAIN=\"MateWeather\"	\
	-DMATELOCALEDIR=\""$(datadir)/locale"\" \
	-DMATEWEATHER_XML_LOCATION_DIR=\""$(pkgdatadir)"\"

libmateweather_la_LIBADD = \
	-lm		\
	$(GTK_LIBS)	\
	$(LIBXML_LIBS)	\
	$(SQLITE_LIBS) $(JSON_GLIB_LIBS) $(LIBSOUP_LIBS)	\
	$(GIO_LIBS) \
	$(REGEX_LIBS)

libmateweather_la_LDFLAGS = \
	-version-info $(LT_VERSION) -no-undefined

test_metar_SOURCES = test_metar.c
test_metar_CPPFLAGS = $(AM_CPPFLAGS) $(LIBSOUP_CFLAGS)
test_metar_LDADD = libmateweather.la $(GTK_LIBS)

test_locations_SOURCES = test_locations.c
test_locations_LDADD = libmateweather.la $(GTK_LIBS)

test_sun_moon_SOURCES = test_sun_moon.c
test_sun_moon_CPPFLAGS = $(AM_CPPFLAGS) $(LIBSOUP_CFLAGS)
test_sun_moon_LDADD = libmateweather.la $(GTK_LIBS) $(LIBM)

test_libmateweather_SOURCES = test_libmateweather.c
test_libmateweather_LDADD = libmateweather.la $(GTK_LIBS)

AM_TESTS_ENVIRONMENT = \
	MATEWEATHER_XML_LOCATION_DIR=$(top_builddir)/data

mateweather-enum-types.h: $(mateweather_new_headers)
	$(AM_V_GEN)( cd $(srcdir) && $(GLIB_MKENUMS) --template mateweather-enum-types.h.tmpl \
		$(mateweather_new_headers) ) > mateweather-enum-types.h.tmp \
	&& mv mateweather-enum-types.h.tmp mateweather-enum-types.h \
	|| rm -f mateweather-enum-type.h.tmp

mateweather-enum-types.c: $(libmateweatherinclude_HEADERS)
	$(AM_V_GEN)( cd $(srcdir) && $(GLIB_MKENUMS) --template mateweather-enum-types.c.tmpl \
		$(mateweather_new_headers) ) > mateweather-enum-types.c.tmp \
	&& mv mateweather-enum-types.c.tmp mateweather-enum-types.c \
	|| rm -f mateweather-enum-type.c.tmp


BUILT_SOURCES = mateweather-enum-types.c mateweather-enum-types.h

pkgconfigdir = $(libdir)/pkgconfig
pkgconfig_DATA = mateweather.pc

gsettingsschema_in_files = org.mate.weather.gschema.xml.in
gsettings_SCHEMAS = $(gsettingsschema_in_files:.xml.in=.xml)
@GSETTINGS_RULES@

EXTRA_DIST = mateweather.pc.in mateweather-uninstalled.pc.in $(gsettingsschema_in_files)

CLEANFILES = $(noinst_PROGRAMS) $(BUILT_SOURCES) $(gsettings_SCHEMAS) *.gschema.valid

-include $(top_srcdir)/git.mk

geodataheadersdir = $(includedir)/libmateweather
geodataheaders_HEADERS = weather-geodata.h
