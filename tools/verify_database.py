#!/usr/bin/python3
"""Validate a generated provider database."""

import argparse
import sqlite3
from pathlib import Path


def verify(path):
    uri = "file:{}?mode=ro".format(path.resolve().as_posix())
    connection = sqlite3.connect(uri, uri=True)
    try:
        if connection.execute("PRAGMA integrity_check").fetchone() != ("ok",):
            raise RuntimeError("integrity_check failed")
        metadata = dict(connection.execute("SELECT key, value FROM metadata"))
        if metadata.get("schema_version") != "1":
            raise RuntimeError("unsupported schema version")
        place_count = connection.execute("SELECT count(*) FROM places").fetchone()[0]
        rtree_count = connection.execute("SELECT count(*) FROM place_rtree").fetchone()[0]
        if place_count < 200000 or place_count != rtree_count:
            raise RuntimeError("place count is missing or inconsistent")
        country_count = connection.execute("SELECT count(*) FROM countries").fetchone()[0]
        part_count = connection.execute("SELECT count(*) FROM country_parts").fetchone()[0]
        part_rtree_count = connection.execute("SELECT count(*) FROM country_rtree").fetchone()[0]
        if country_count < 200 or part_count == 0 or part_count != part_rtree_count:
            raise RuntimeError("country boundaries are missing or inconsistent")
    finally:
        connection.close()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("database", type=Path)
    arguments = parser.parse_args()
    verify(arguments.database)


if __name__ == "__main__":
    main()
