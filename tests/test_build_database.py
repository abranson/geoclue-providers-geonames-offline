#!/usr/bin/python3

import hashlib
import json
import sqlite3
import sys
import tempfile
import unittest
from unittest import mock
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import build_database  # noqa: E402
import update_data  # noqa: E402


class BuildDatabaseTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        self.sources = self.root / "sources"
        self.sources.mkdir()
        self.write_sources()

    def tearDown(self):
        self.temporary.cleanup()

    def write_sources(self):
        (self.sources / "countryInfo.txt").write_text(
            "AA\tAAA\t001\tAA\tAlpha\tCapital\t1\t1\tEU\t.aa\tEUR\tEuro\t1\t\t\ten\t1\t\t\n"
            "BB\tBBB\t002\tBB\tBeta\tCapital\t1\t1\tOC\t.bb\tEUR\tEuro\t1\t\t\ten\t2\t\t\n",
            encoding="utf-8",
        )
        (self.sources / "admin1CodesASCII.txt").write_text(
            "AA.01\tAlpha Region\tAlpha Region\t10\n", encoding="utf-8"
        )
        (self.sources / "admin2Codes.txt").write_text(
            "AA.01.02\tAlpha Area\tAlpha Area\t20\n", encoding="utf-8"
        )
        city = (
            "100\tAlpha City\tAlpha City\t\t0\t179.8\tP\tPPL\tAA\t\t01\t02\t\t\t500\t\t\tUTC\t2026-09-11\n"
            "101\tTie Small\tTie Small\t\t0\t1\tP\tPPL\tAA\t\t01\t02\t\t\t500\t\t\tUTC\t2026-09-11\n"
            "102\tTie Large\tTie Large\t\t0\t-1\tP\tPPL\tAA\t\t01\t02\t\t\t1000\t\t\tUTC\t2026-09-11\n"
        )
        self.write_zip("cities500.zip", "cities500.txt", city)
        shapes = "geoNameId\tgeoJSON\n" + "1\t" + json.dumps(
            {
                "type": "Polygon",
                "coordinates": [[
                    [179.0, -1.0], [-179.0, -1.0], [-179.0, 1.0],
                    [179.0, 1.0], [179.0, -1.0],
                ]],
            },
            separators=(",", ":"),
        ) + "\n"
        self.write_zip("shapes_all_low.zip", "shapes_all_low.txt", shapes)

    def write_zip(self, name, member, contents):
        with zipfile.ZipFile(str(self.sources / name), "w", zipfile.ZIP_DEFLATED) as archive:
            info = zipfile.ZipInfo(member, (2026, 9, 11, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(info, contents.encode("utf-8"))

    def test_generation_is_deterministic_and_indexed(self):
        first = self.root / "first.sqlite"
        second = self.root / "second.sqlite"
        build_database.build_database(self.sources, first, "2026-09-11")
        build_database.build_database(self.sources, second, "2026-09-11")
        self.assertEqual(hashlib.sha256(first.read_bytes()).digest(),
                         hashlib.sha256(second.read_bytes()).digest())
        connection = sqlite3.connect(str(first))
        try:
            self.assertEqual(("ok",), connection.execute("PRAGMA integrity_check").fetchone())
            self.assertEqual(3, connection.execute("SELECT count(*) FROM places").fetchone()[0])
            self.assertEqual(3, connection.execute("SELECT count(*) FROM place_rtree").fetchone()[0])
            bounds = connection.execute(
                "SELECT min_longitude,max_longitude FROM country_rtree"
            ).fetchone()
            self.assertLess(bounds[1] - bounds[0], 5.0)
            self.assertGreater(bounds[1], 180.0)
        finally:
            connection.close()

    def test_metadata_records_source_hashes(self):
        output = self.root / "database.sqlite"
        build_database.build_database(self.sources, output, "2026-09-11")
        connection = sqlite3.connect(str(output))
        try:
            metadata = dict(connection.execute("SELECT key,value FROM metadata"))
        finally:
            connection.close()
        self.assertEqual("1", metadata["schema_version"])
        self.assertEqual("2026-09-11", metadata["snapshot_date"])
        for name in build_database.EXPECTED_FILES:
            expected = hashlib.sha256((self.sources / name).read_bytes()).hexdigest()
            self.assertEqual(expected, metadata["sha256_" + name])

    def test_missing_input_is_rejected(self):
        (self.sources / "admin2Codes.txt").unlink()
        with self.assertRaisesRegex(RuntimeError, "admin2Codes.txt"):
            build_database.build_database(
                self.sources, self.root / "database.sqlite", "2026-09-11"
            )

    def test_malformed_place_is_rejected(self):
        malformed = (
            "not-an-id\tBroken\tBroken\t\t0\t0\tP\tPPL\tAA\t\t01\t02\t\t\t500"
            "\t\t\tUTC\t2026-09-11\n"
        )
        self.write_zip("cities500.zip", "cities500.txt", malformed)
        with self.assertRaises(ValueError):
            build_database.build_database(
                self.sources, self.root / "database.sqlite", "2026-09-11"
            )

    def test_update_records_provenance(self):
        output = self.root / "geonames.sqlite"
        metadata = self.root / "SOURCES.md"
        checksum = self.root / "geonames.sqlite.sha256"
        with mock.patch.object(update_data, "verify"):
            digest = update_data.refresh(
                self.sources, output, metadata, checksum, "2026-09-11"
            )
        self.assertTrue(output.is_file())
        self.assertIn(digest, metadata.read_text(encoding="utf-8"))
        self.assertEqual(
            "{}  geonames.sqlite\n".format(digest),
            checksum.read_text(encoding="utf-8"),
        )


if __name__ == "__main__":
    unittest.main()
