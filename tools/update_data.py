#!/usr/bin/python3
"""Refresh the tracked database from manually downloaded GeoNames exports."""

import argparse
import os
import tempfile
from datetime import datetime
from pathlib import Path

from build_database import EXPECTED_FILES, build_database, sha256
from verify_database import verify


ROOT = Path(__file__).resolve().parents[1]
SOURCE_URLS = (
    ("cities500.zip", "https://download.geonames.org/export/dump/cities500.zip"),
    ("countryInfo.txt", "https://download.geonames.org/export/dump/countryInfo.txt"),
    (
        "admin1CodesASCII.txt",
        "https://download.geonames.org/export/dump/admin1CodesASCII.txt",
    ),
    ("admin2Codes.txt", "https://download.geonames.org/export/dump/admin2Codes.txt"),
    (
        "shapes_all_low.zip",
        "https://download.geonames.org/export/dump/shapes_all_low.zip",
    ),
)


def validate_snapshot_date(value):
    try:
        datetime.strptime(value, "%Y-%m-%d")
    except ValueError:
        raise argparse.ArgumentTypeError("snapshot date must use YYYY-MM-DD")
    return value


def write_text_atomic(path, contents):
    path.parent.mkdir(parents=True, exist_ok=True)
    descriptor, temporary_name = tempfile.mkstemp(
        prefix=path.name + ".", suffix=".tmp", dir=str(path.parent)
    )
    temporary = Path(temporary_name)
    try:
        with os.fdopen(descriptor, "w", encoding="utf-8", newline="\n") as output:
            output.write(contents)
        os.chmod(str(temporary), 0o644)
        os.replace(str(temporary), str(path))
    finally:
        if temporary.exists():
            temporary.unlink()


def sources_document(sources, database, snapshot_date):
    lines = [
        "# GeoNames snapshot sources",
        "",
        "Retrieval and snapshot date: **{}**".format(snapshot_date),
        "",
        "The raw exports are not redistributed in this repository. The generated",
        "SQLite database is derived from GeoNames data licensed under CC BY 4.0.",
        "It selects canonical place and administrative names, filters the simplified",
        "boundary export to countries, and adds indexes for offline lookup.",
        "",
        "| File | Source URL | SHA-256 |",
        "| --- | --- | --- |",
    ]
    for name, url in SOURCE_URLS:
        lines.append("| `{}` | `{}` | `{}` |".format(name, url, sha256(sources / name)))
    lines.extend(
        [
            "",
            "## Generated artifact",
            "",
            "| File | Size (bytes) | SHA-256 |",
            "| --- | ---: | --- |",
            "| `geonames.sqlite` | {} | `{}` |".format(
                database.stat().st_size, sha256(database)
            ),
            "",
            "The upstream export documentation and attribution terms are at",
            "https://www.geonames.org/export/.",
            "",
        ]
    )
    return "\n".join(lines)


def refresh(sources, output, metadata, checksum, snapshot_date):
    missing = [name for name in EXPECTED_FILES if not (sources / name).is_file()]
    if missing:
        raise RuntimeError("missing source files: " + ", ".join(missing))

    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(
        prefix="geonames-update-", dir=str(output.parent)
    ) as root:
        candidate = Path(root) / output.name
        build_database(sources, candidate, snapshot_date)
        verify(candidate)
        document = sources_document(sources, candidate, snapshot_date)
        digest = sha256(candidate)
        os.replace(str(candidate), str(output))

    write_text_atomic(metadata, document)
    write_text_atomic(checksum, "{}  {}\n".format(digest, output.name))
    return digest


def main():
    parser = argparse.ArgumentParser(
        description="Build and record a GeoNames database from downloaded exports"
    )
    parser.add_argument("--snapshot-date", required=True, type=validate_snapshot_date)
    parser.add_argument("--sources", type=Path, default=ROOT / "data" / "sources")
    parser.add_argument("--output", type=Path, default=ROOT / "data" / "geonames.sqlite")
    parser.add_argument("--metadata", type=Path, default=ROOT / "data" / "SOURCES.md")
    parser.add_argument(
        "--checksum", type=Path, default=ROOT / "data" / "geonames.sqlite.sha256"
    )
    arguments = parser.parse_args()
    digest = refresh(
        arguments.sources,
        arguments.output,
        arguments.metadata,
        arguments.checksum,
        arguments.snapshot_date,
    )
    print("Updated {} ({})".format(arguments.output, digest))


if __name__ == "__main__":
    main()
