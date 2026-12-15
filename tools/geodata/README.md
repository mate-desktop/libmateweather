# Optional geographical database

The coordinate weather implementation supports local
city and postal-code searches using a SQLite database
derived from GeoNames.

The database is optional and is not required for
traditional weather station selection, automatic
location detection, or direct coordinate entry.

## Data sources and licensing

Geographical data are provided by GeoNames:
https://www.geonames.org/

The source datasets are licensed under the Creative
Commons Attribution 4.0 International license:
https://creativecommons.org/licenses/by/4.0/

The generated database is a modified representation
of these datasets, including normalized search keys,
selected fields, indexes and administrative metadata.

Distributors must retain the attribution and license
information when redistributing the database.

Postal-code dataset documentation:
ht(
    cd ~/libmateweather-upstream || exit 1

    cat > tools/geodata/README.md <<'EOF'
# Optional geographical database

The coordinate weather implementation supports local
city and postal-code searches using a SQLite database
derived from GeoNames.

The database is optional and is not required for
traditional weather station selection, automatic
location detection, or direct coordinate entry.

## Data sources and licensing

Geographical data are provided by GeoNames:
https://www.geonames.org/

The source datasets are licensed under the Creative
Commons Attribution 4.0 International license:
https://creativecommons.org/licenses/by/4.0/

The generated database is a modified representation
of these datasets, including normalized search keys,
selected fields, indexes and administrative metadata.

Distributors must retain the attribution and license
information when redistributing the database.

Postal-code dataset documentation:
https://download.geonames.org/export/zip/readme.txt

## Building the database

Python 3 with its standard sqlite3 and zipfile modules
is required.

Run the following commands from a separate working
directory, not from the source repository:

    curl -fLO https://download.geonames.org/export/dump/cities500.zip
    curl -fL https://download.geonames.org/export/zip/allCountries.zip -o postal-codes.zip
    curl -fLO https://download.geonames.org/export/dump/countryInfo.txt
    curl -fLO https://download.geonames.org/export/dump/admin1CodesASCII.txt
    curl -fLO https://download.geonames.org/export/dump/admin2Codes.txt

Run build-geodata.py followed by add-regions.py from
the directory containing the downloaded files.

Both scripts perform SQLite integrity checks.
The completed locations.db uses schema version 2.

## Distribution

Install locations.db under:

    ${datadir}/mateweather/geodata/locations.db

For typical Linux distributions this resolves to:

    /usr/share/mateweather/geodata/locations.db

A separate architecture-independent data package,
such as mateweather-geodata, is recommended.

The generated database and downloaded archives should
not be committed to the source repository.

Distributors should record source snapshot dates and
checksums for reproducible package builds.

Normal application compilation should not require
downloading geographical datasets.

## Limitations

The database is approximately 200 MiB, depending on
the source snapshot.

City and postal-code coverage is not exhaustive.
Some countries provide only partial postal codes.
Coordinates may represent approximate locations or
postal-code centroids rather than individual addresses.

Searches are performed locally without contacting
a remote geocoding service.
