# GeoNames snapshot sources

Retrieval and snapshot date: **2026-09-11**

The raw exports are not redistributed in this repository. The generated
SQLite database is derived from GeoNames data licensed under CC BY 4.0.
It selects canonical place and administrative names, filters the simplified
boundary export to countries, and adds indexes for offline lookup.

| File | Source URL | SHA-256 |
| --- | --- | --- |
| `cities500.zip` | `https://download.geonames.org/export/dump/cities500.zip` | `060245a4f6914e253d87a09a1344ed274c659ba736f5d445ab0c7ca4effeee1e` |
| `countryInfo.txt` | `https://download.geonames.org/export/dump/countryInfo.txt` | `93bafc525813f22e4711ff9ed6d626343094ce48c26388dc7c49189b3d7d5512` |
| `admin1CodesASCII.txt` | `https://download.geonames.org/export/dump/admin1CodesASCII.txt` | `590651498043f674accda2b7f46d21286cda0e290b02f8561c5005eee9a5448c` |
| `admin2Codes.txt` | `https://download.geonames.org/export/dump/admin2Codes.txt` | `c3833297969c8cd487624763628a3a165387bcc15f3708d6a1e24eac05a78ceb` |
| `shapes_all_low.zip` | `https://download.geonames.org/export/dump/shapes_all_low.zip` | `e040975ccce027ccaf33b7485d0ff0ac41c426afea7827119420fd93f63c9c6d` |

## Generated artifact

| File | Size (bytes) | SHA-256 |
| --- | ---: | --- |
| `geonames.sqlite` | 36167680 | `f58303476d3e08599c78fa0816d13b4483e86dfa60ea43d54ccaaa7f67d69ecb` |

The upstream export documentation and attribution terms are at
https://www.geonames.org/export/.
