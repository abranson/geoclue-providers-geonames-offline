# Offline GeoNames provider for GeoClue 0.12

`geoclue-geonames-offline` is a Sailfish OS session-D-Bus provider for the
legacy GeoClue 0.12 API. It resolves coordinates against a read-only local
GeoNames database and never makes network requests.

The provider exports `org.freedesktop.Geoclue.ReverseGeocode` and
`org.freedesktop.Geoclue.Address`. Reverse geocoding is independent of GPS.
The Address interface lazily obtains positions from the Sailfish Hybris
provider, then emits the corresponding offline address.

The packaged database contains canonical names from `cities500`, country
information, first- and second-level administrative names, and simplified
country boundaries. It intentionally does not provide streets, postal codes,
forward geocoding, alternate names, or an on-device data updater.

## Updating the database

The generated `data/geonames.sqlite` snapshot is tracked, but its raw GeoNames
inputs are deliberately excluded from the repository. Download these files
without renaming them and place them in `data/sources/`:

- `https://download.geonames.org/export/dump/cities500.zip`
- `https://download.geonames.org/export/dump/countryInfo.txt`
- `https://download.geonames.org/export/dump/admin1CodesASCII.txt`
- `https://download.geonames.org/export/dump/admin2Codes.txt`
- `https://download.geonames.org/export/dump/shapes_all_low.zip`

Then refresh the tracked database using the date on which the inputs were
downloaded:

```sh
python3 tools/update_data.py --snapshot-date YYYY-MM-DD
```

The update tool validates the input set and generated database, atomically
replaces `data/geonames.sqlite`, and rewrites `data/SOURCES.md` and
`data/geonames.sqlite.sha256` with the new provenance. The raw files remain
ignored locally under `data/sources/`.

Run `python3 -m unittest discover -s tests -p 'test_*.py'` for generator and
update-tool tests. The RPM build verifies the tracked database and checksum
before compiling the Qt 5.6 service.

## Licensing

Provider code is LGPL-2.1-or-later. Bundled GeoNames data is licensed under
CC BY 4.0; see `COPYING-DATA` and `data/SOURCES.md`.

## GitHub RPM builds

GitHub Actions builds and tests the AArch64 provider and data packages using a
pinned Sailfish OS 5.2 SDK. Branch and tag builds upload the two RPMs and build
logs as workflow artifacts. Successful builds on `master` also publish both
packages to `abranson/repo` under `aarch64/`, updating its RPM repository metadata.

Publishing requires the repository secret `PUBLISH_REPO_TOKEN`, with write access
to the package repository. Publication replaces only this provider's packages;
other applications in the shared repository are preserved. The existing OBS
configuration is independent of this workflow.

Tags in `VERSION-RELEASE` form (for example, `0.1.0-1`) also publish a GitHub
Release with both RPMs for Harpoon and manual installation. The tagged commit
must be on `master`, and the tag must match both RPM versions and releases.
Rerunning a tag build replaces its release assets without changing release notes.
This uses the workflow's `GITHUB_TOKEN`; no additional secret is needed.
