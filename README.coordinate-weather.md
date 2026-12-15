# Coordinate-based weather

This implementation adds coordinate-based weather
retrieval alongside the existing station provider.

The associated MATE Weather applet supports:

- Traditional weather station selection.
- Manual coordinates and optional local place search.
- Automatic location detection through GeoClue.

Station selection remains the default.

## Weather provider

Coordinate weather uses the MET Norway Locationforecast
2.0 compact JSON endpoint.

Weather data: Norwegian Meteorological Institute.
https://www.met.no/

License: Creative Commons Attribution 4.0 International.
https://creativecommons.org/licenses/by/4.0/

The application selects a forecast time near the
current time and converts available measurements into
libmateweather's internal representation and display
units. Displayed conditions are model estimates,
not direct weather station observations.

Provider documentation:
https://api.met.no/weatherapi/locationforecast/2.0/documentation

Terms of Service:
https://docs.api.met.no/doc/TermsOfService.html

## Privacy

Coordinate weather requests transmit geographical
coordinates to MET Norway over HTTPS. The provider
may retain coordinates and client IP addresses in
its access logs.

Automatic location detection uses the system GeoClue
service and is subject to its configuration and
location permissions.

Optional city and postal-code searches use a local
SQLite database rather than a remote search service.

Cached weather responses are stored locally under
the user's XDG cache directory.

## Caching

Successful responses are cached persistently.
The implementation uses a conservative three-hour
minimum cache lifetime and honors later HTTP expiry
times. Conditional requests use Last-Modified
information when available.

## Development status

This implementation is proposed for upstream review.

Live retrieval, repeated updates, offline cache reuse
across process launches and immediate cancellation
have been tested.

Remaining review items include failed-request backoff,
concurrent request coordination, aggregate provider
traffic limits, mid-download cancellation and
conditional HTTP response handling.

The coordinate provider does not yet implement every
field available through traditional station weather.

Full provider compliance and production readiness
must be established before general deployment.

See tools/geodata/README.md for geographical database
generation and distribution instructions.
