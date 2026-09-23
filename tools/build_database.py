#!/usr/bin/python3
"""Build the deterministic read-only GeoNames lookup database."""

import argparse
import hashlib
import json
import os
import sqlite3
import tempfile
import zipfile
from pathlib import Path


SCHEMA_VERSION = "1"
EXPECTED_FILES = (
    "cities500.zip",
    "countryInfo.txt",
    "admin1CodesASCII.txt",
    "admin2Codes.txt",
    "shapes_all_low.zip",
)


def sha256(path):
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def read_tab_file(path):
    with path.open("r", encoding="utf-8", newline="") as source:
        for line in source:
            line = line.rstrip("\r\n")
            if line and not line.startswith("#"):
                yield line.split("\t")


def read_zip_tab_file(path, member):
    with zipfile.ZipFile(str(path)) as archive:
        with archive.open(member) as raw:
            for encoded in raw:
                line = encoded.decode("utf-8").rstrip("\r\n")
                if line and not line.startswith("#"):
                    yield line.split("\t")


def load_countries(path):
    countries = {}
    by_id = {}
    for fields in read_tab_file(path):
        if len(fields) < 17 or fields[0] == "ISO":
            continue
        item = (int(fields[16]), fields[0], fields[4])
        countries[fields[0]] = item
        by_id[item[0]] = item
    return countries, by_id


def load_admin(path):
    result = {}
    for fields in read_tab_file(path):
        if len(fields) >= 2:
            result[fields[0]] = fields[1]
    return result


def unwrap_ring(ring, target_center=None):
    if not ring:
        return []
    output = [[float(ring[0][0]), float(ring[0][1])]]
    for point in ring[1:]:
        longitude = float(point[0])
        latitude = float(point[1])
        previous = output[-1][0]
        while longitude - previous > 180.0:
            longitude -= 360.0
        while longitude - previous < -180.0:
            longitude += 360.0
        output.append([longitude, latitude])
    center = (min(point[0] for point in output) + max(point[0] for point in output)) / 2.0
    if target_center is None:
        while center > 180.0:
            for point in output:
                point[0] -= 360.0
            center -= 360.0
        while center < -180.0:
            for point in output:
                point[0] += 360.0
            center += 360.0
    else:
        while center - target_center > 180.0:
            for point in output:
                point[0] -= 360.0
            center -= 360.0
        while center - target_center < -180.0:
            for point in output:
                point[0] += 360.0
            center += 360.0
    return output


def normalized_polygons(geometry):
    geometry_type = geometry.get("type")
    coordinates = geometry.get("coordinates", [])
    if geometry_type == "Polygon":
        polygons = [coordinates]
    elif geometry_type == "MultiPolygon":
        polygons = coordinates
    else:
        return []
    result = []
    for polygon in polygons:
        if not polygon or len(polygon[0]) < 4:
            continue
        outer = unwrap_ring(polygon[0])
        center = (min(point[0] for point in outer) + max(point[0] for point in outer)) / 2.0
        rings = [outer]
        rings.extend(unwrap_ring(ring, center) for ring in polygon[1:] if len(ring) >= 4)
        result.append(rings)
    return result


def create_schema(connection):
    connection.executescript(
        """
        PRAGMA page_size=4096;
        PRAGMA auto_vacuum=NONE;
        PRAGMA journal_mode=OFF;
        PRAGMA synchronous=OFF;
        PRAGMA temp_store=MEMORY;
        PRAGMA locking_mode=EXCLUSIVE;
        CREATE TABLE metadata (
            key TEXT PRIMARY KEY,
            value TEXT NOT NULL
        ) WITHOUT ROWID;
        CREATE TABLE countries (
            id INTEGER PRIMARY KEY,
            code TEXT NOT NULL UNIQUE,
            name TEXT NOT NULL
        );
        CREATE TABLE admin1 (
            code TEXT PRIMARY KEY,
            name TEXT NOT NULL
        ) WITHOUT ROWID;
        CREATE TABLE admin2 (
            code TEXT PRIMARY KEY,
            name TEXT NOT NULL
        ) WITHOUT ROWID;
        CREATE TABLE places (
            id INTEGER PRIMARY KEY,
            name TEXT NOT NULL,
            latitude REAL NOT NULL,
            longitude REAL NOT NULL,
            country_code TEXT NOT NULL,
            admin1_code TEXT NOT NULL,
            admin2_code TEXT NOT NULL,
            population INTEGER NOT NULL
        );
        CREATE VIRTUAL TABLE place_rtree USING rtree(
            id, min_latitude, max_latitude, min_longitude, max_longitude
        );
        CREATE TABLE country_parts (
            id INTEGER PRIMARY KEY,
            country_id INTEGER NOT NULL,
            polygon_json TEXT NOT NULL
        );
        CREATE VIRTUAL TABLE country_rtree USING rtree(
            id, min_latitude, max_latitude, min_longitude, max_longitude
        );
        CREATE INDEX places_country_code ON places(country_code);
        """
    )


def build_database(sources, output, snapshot_date):
    missing = [name for name in EXPECTED_FILES if not (sources / name).is_file()]
    if missing:
        raise RuntimeError("missing source files: " + ", ".join(missing))

    output.parent.mkdir(parents=True, exist_ok=True)
    descriptor, temporary_name = tempfile.mkstemp(
        prefix=output.name + ".", suffix=".tmp", dir=str(output.parent)
    )
    os.close(descriptor)
    temporary = Path(temporary_name)
    try:
        connection = sqlite3.connect(str(temporary))
        try:
            create_schema(connection)
            countries, countries_by_id = load_countries(sources / "countryInfo.txt")
            admin1 = load_admin(sources / "admin1CodesASCII.txt")
            admin2 = load_admin(sources / "admin2Codes.txt")

            connection.executemany(
                "INSERT INTO countries(id, code, name) VALUES (?, ?, ?)",
                sorted(countries.values()),
            )
            connection.executemany(
                "INSERT INTO admin1(code, name) VALUES (?, ?)", sorted(admin1.items())
            )
            connection.executemany(
                "INSERT INTO admin2(code, name) VALUES (?, ?)", sorted(admin2.items())
            )

            place_count = 0
            for fields in read_zip_tab_file(sources / "cities500.zip", "cities500.txt"):
                if len(fields) < 19:
                    continue
                place_id = int(fields[0])
                latitude = float(fields[4])
                longitude = float(fields[5])
                population = int(fields[14] or 0)
                connection.execute(
                    "INSERT INTO places VALUES (?, ?, ?, ?, ?, ?, ?, ?)",
                    (
                        place_id,
                        fields[1],
                        latitude,
                        longitude,
                        fields[8],
                        fields[10],
                        fields[11],
                        population,
                    ),
                )
                connection.execute(
                    "INSERT INTO place_rtree VALUES (?, ?, ?, ?, ?)",
                    (place_id, latitude, latitude, longitude, longitude),
                )
                place_count += 1

            part_id = 0
            for fields in read_zip_tab_file(
                sources / "shapes_all_low.zip", "shapes_all_low.txt"
            ):
                if len(fields) != 2 or fields[0] == "geoNameId":
                    continue
                country_id = int(fields[0])
                if country_id not in countries_by_id:
                    continue
                geometry = json.loads(fields[1])
                for polygon in normalized_polygons(geometry):
                    outer = polygon[0]
                    latitudes = [point[1] for point in outer]
                    longitudes = [point[0] for point in outer]
                    part_id += 1
                    connection.execute(
                        "INSERT INTO country_parts VALUES (?, ?, ?)",
                        (
                            part_id,
                            country_id,
                            json.dumps(polygon, ensure_ascii=False, separators=(",", ":")),
                        ),
                    )
                    connection.execute(
                        "INSERT INTO country_rtree VALUES (?, ?, ?, ?, ?)",
                        (
                            part_id,
                            min(latitudes),
                            max(latitudes),
                            min(longitudes),
                            max(longitudes),
                        ),
                    )

            metadata = {
                "schema_version": SCHEMA_VERSION,
                "snapshot_date": snapshot_date,
                "place_count": str(place_count),
                "country_part_count": str(part_id),
            }
            for name in EXPECTED_FILES:
                metadata["sha256_" + name] = sha256(sources / name)
            connection.executemany(
                "INSERT INTO metadata(key, value) VALUES (?, ?)", sorted(metadata.items())
            )
            connection.commit()
            connection.execute("PRAGMA optimize")
            connection.execute("VACUUM")
            check = connection.execute("PRAGMA integrity_check").fetchone()
            if check != ("ok",):
                raise RuntimeError("generated database failed integrity_check")
        finally:
            connection.close()
        os.chmod(str(temporary), 0o644)
        os.replace(str(temporary), str(output))
    finally:
        if temporary.exists():
            temporary.unlink()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--sources", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--snapshot-date", required=True)
    arguments = parser.parse_args()
    build_database(arguments.sources, arguments.output, arguments.snapshot_date)


if __name__ == "__main__":
    main()
