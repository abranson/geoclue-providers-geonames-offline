Name:       geoclue-provider-geonames-offline
Version:    0.1.0
Release:    1
Summary:    Offline GeoNames reverse-geocoding provider for GeoClue
Group:      System/Libraries
License:    LGPL-2.1-or-later
URL:        https://www.geonames.org/export/
Source0:    %{name}-%{version}.tar.gz

BuildRequires:  python3-base
BuildRequires:  python3-sqlite
BuildRequires:  pkgconfig(Qt5Core)
BuildRequires:  pkgconfig(Qt5DBus)
BuildRequires:  pkgconfig(Qt5Test)
Requires:       %{name}-data = %{version}-%{release}

%description
A session-D-Bus provider for the legacy GeoClue 0.12 API. It performs
coordinate-to-place lookup from a local GeoNames database and optionally
converts positions from the Sailfish Hybris provider into Address updates.

%package data
Summary:    GeoNames data for the offline GeoClue provider
License:    CC-BY-4.0

%description data
A dated cities500, administrative-name, country, and simplified-boundary
snapshot used by geoclue-provider-geonames-offline. The installed database is
read-only and is updated only by RPM upgrades.

%prep
%autosetup -n %{name}-%{version}

%build
(cd data && sha256sum -c geonames.sqlite.sha256)
python3 tools/verify_database.py data/geonames.sqlite

mkdir -p build-service
cd build-service
%qmake5 ../geoclue-providers-geonames-offline.pro
%make_build

%check
python3 -m unittest discover -s tests -p 'test_*.py'
mkdir -p build-tests
cd build-tests
%qmake5 ../tests/tests.pro
%make_build
GEOCLUE_TEST_DATABASE=../data/geonames.sqlite ./tst_placedatabase
dbus-run-session -- env GEOCLUE_TEST_DATABASE=../data/geonames.sqlite \
    ./tst_provider

%install
cd build-service
%qmake5_install
cd ..
install -D -m 0444 data/geonames.sqlite \
    %{buildroot}%{_datadir}/geoclue-provider-geonames-offline/geonames.sqlite
install -D -m 0444 data/SOURCES.md \
    %{buildroot}%{_datadir}/doc/%{name}-data/SOURCES.md
install -D -m 0444 data/geonames.sqlite.sha256 \
    %{buildroot}%{_datadir}/doc/%{name}-data/geonames.sqlite.sha256

%files
%license COPYING
%{_libexecdir}/geoclue-geonames-offline
%{_datadir}/dbus-1/services/org.freedesktop.Geoclue.Providers.GeonamesOffline.service
%{_datadir}/geoclue-providers/geoclue-geonames-offline.provider

%files data
%license COPYING-DATA
%{_datadir}/doc/%{name}-data/SOURCES.md
%{_datadir}/doc/%{name}-data/geonames.sqlite.sha256
%dir %{_datadir}/geoclue-provider-geonames-offline
%{_datadir}/geoclue-provider-geonames-offline/geonames.sqlite

%changelog
* Fri Sep 11 2026 Andrew Branson <andrew@jollamobile.com> - 0.1.0-1
- Initial offline GeoNames provider
