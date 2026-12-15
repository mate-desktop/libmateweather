import sqlite3
from pathlib import Path

def records(filename):
    with open(filename, encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            yield line.rstrip("\r\n").split("\t")

db = sqlite3.connect("locations.db")

with db:
    db.executescript("""
    DROP VIEW IF EXISTS location_search;
    DROP TABLE IF EXISTS countries;
    DROP TABLE IF EXISTS admin1;
    DROP TABLE IF EXISTS admin2;

    CREATE TABLE countries (
        code TEXT PRIMARY KEY,
        name TEXT NOT NULL
    );

    CREATE TABLE admin1 (
        code TEXT PRIMARY KEY,
        name TEXT NOT NULL
    );

    CREATE TABLE admin2 (
        code TEXT PRIMARY KEY,
        name TEXT NOT NULL
    );
    """)

    db.executemany(
        "INSERT OR REPLACE INTO countries VALUES (?,?)",
        ((r[0], r[4]) for r in records("countryInfo.txt")
         if len(r) >= 5)
    )

    for table, filename in [
        ("admin1", "admin1CodesASCII.txt"),
        ("admin2", "admin2Codes.txt"),
    ]:
        db.executemany(
            f"INSERT OR REPLACE INTO {table} VALUES (?,?)",
            ((r[0], r[1]) for r in records(filename)
             if len(r) >= 2)
        )

    db.execute("""
        CREATE VIEW location_search AS
        SELECT
            c.name,
            c.search_name,
            c.country AS country_code,
            COALESCE(n.name, c.country) AS country,
            COALESCE(a.name, c.region, '') AS region,
            c.latitude,
            c.longitude,
            c.population,
            '' AS postal_code,
            'city' AS source
        FROM cities c
        LEFT JOIN countries n ON n.code = c.country
        LEFT JOIN admin1 a
            ON a.code = c.country || '.' || c.region
    """)

    db.execute("""
        INSERT OR REPLACE INTO metadata
        VALUES ('schema_version', '2')
    """)

    for table in ("countries", "admin1", "admin2"):
        count = db.execute(
            f"SELECT COUNT(*) FROM {table}"
        ).fetchone()[0]

        assert count > 0
        print(f"{table}: {count:,}")

assert db.execute("PRAGMA quick_check").fetchone()[0] == "ok"

print("\nRice city results:")

for row in db.execute("""
    SELECT name, region, country
    FROM location_search
    WHERE search_name = 'rice'
      AND country_code = 'US'
    ORDER BY population DESC
    LIMIT 10
"""):
    print(", ".join(row))

print("\nRice postal code results:")

for row in db.execute("""
    SELECT DISTINCT p.name, p.region, c.name, p.postal_code
    FROM postal_codes p
    JOIN countries c ON c.code = p.country
    WHERE p.search_code = '75155'
      AND p.country = 'US'
    LIMIT 5
"""):
    print(", ".join(row))

db.close()

print(f"\nDatabase size: "
      f"{Path('locations.db').stat().st_size / 1048576:.1f} MiB")
