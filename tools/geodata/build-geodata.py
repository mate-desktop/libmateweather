import sqlite3
import zipfile
import unicodedata
from pathlib import Path

def normalize(text):
    return "".join(
        c for c in unicodedata.normalize("NFKD", text.casefold())
        if not unicodedata.combining(c)
    ).strip()

def records(archive, filename):
    with zipfile.ZipFile(archive) as z:
        with z.open(filename) as f:
            for line in f:
                yield line.decode("utf-8").rstrip("\r\n").split("\t")

path = Path("locations.db.new")
path.unlink(missing_ok=True)

db = sqlite3.connect(path)

db.executescript("""
CREATE TABLE cities (
    id INTEGER PRIMARY KEY,
    name TEXT NOT NULL,
    search_name TEXT NOT NULL,
    country TEXT NOT NULL,
    region TEXT,
    latitude REAL NOT NULL,
    longitude REAL NOT NULL,
    population INTEGER
);

CREATE TABLE postal_codes (
    country TEXT NOT NULL,
    postal_code TEXT NOT NULL,
    search_code TEXT NOT NULL,
    name TEXT NOT NULL,
    region TEXT,
    latitude REAL NOT NULL,
    longitude REAL NOT NULL
);

CREATE TABLE metadata (
    key TEXT PRIMARY KEY,
    value TEXT NOT NULL
);
""")

cities = 0
postal_codes = 0
skipped = 0

for row in records("cities500.zip", "cities500.txt"):
    try:
        db.execute(
            "INSERT INTO cities VALUES (?,?,?,?,?,?,?,?)",
            (int(row[0]), row[1], normalize(row[1]),
             row[8], row[10], float(row[4]),
             float(row[5]), int(row[14]))
        )
        cities += 1
    except (ValueError, IndexError):
        skipped += 1

db.commit()

for row in records("postal-codes.zip", "allCountries.txt"):
    try:
        db.execute(
            "INSERT INTO postal_codes VALUES (?,?,?,?,?,?,?)",
            (row[0], row[1],
             normalize(row[1]).replace(" ", "").replace("-", ""),
             row[2], row[3], float(row[9]), float(row[10]))
        )
        postal_codes += 1
    except (ValueError, IndexError):
        skipped += 1

db.executescript("""
CREATE INDEX cities_name ON cities(search_name);
CREATE INDEX cities_country ON cities(country, search_name);
CREATE INDEX cities_coordinates ON cities(latitude, longitude);
CREATE INDEX postal_search ON postal_codes(search_code);
CREATE INDEX postal_country ON postal_codes(country, search_code);

INSERT INTO metadata VALUES ('source', 'GeoNames');
INSERT INTO metadata VALUES ('license', 'CC BY 4.0');
INSERT INTO metadata VALUES ('website', 'https://www.geonames.org/');
INSERT INTO metadata VALUES ('schema_version', '1');
""")

db.commit()

assert db.execute("PRAGMA quick_check").fetchone()[0] == "ok"
assert cities > 0 and postal_codes > 0

db.close()
path.replace("locations.db")

print(f"Cities: {cities:,}")
print(f"Postal code records: {postal_codes:,}")
print(f"Skipped records: {skipped:,}")
print(f"Database size: {Path('locations.db').stat().st_size / 1048576:.1f} MiB")
