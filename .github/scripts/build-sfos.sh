#!/bin/bash
# Runs as the SDK user inside the pinned, disposable Sailfish container.
set -euo pipefail

: "${SDK_TARGET:?SDK_TARGET must name the registered SDK base}"
target="${SDK_TARGET}-geonames-offline"
workdir=$(mktemp -d "$HOME/geonames-offline-ci.XXXXXX")
trap 'rm -rf "$workdir"' EXIT

tar -C /source --exclude=./.git --exclude=./ci-artifacts --exclude=./RPMS \
    --exclude=./.mb2 --exclude=./build --exclude=./build-service \
    --exclude=./build-tests --exclude=./data/sources -cf - . | tar -C "$workdir" -xf -
cd "$workdir"

sdk-manage target snapshot --reset=force --no-sync "$SDK_TARGET" "$target"
sb2 -t "$target" -m sdk-install -R zypper --non-interactive ref -f
mb2 -t "$target" --no-snapshot=force --no-vcs-apply --no-fix-version \
    -s rpm/geoclue-provider-geonames-offline.spec build

shopt -s nullglob
packages=()
provider_count=0
data_count=0
for package in RPMS/*.rpm; do
    name=$(rpm -qp --qf '%{NAME}' "$package")
    case "$name" in
        geoclue-provider-geonames-offline) provider_count=$((provider_count + 1)) ;;
        geoclue-provider-geonames-offline-data) data_count=$((data_count + 1)) ;;
        *) continue ;;
    esac
    test "$(rpm -qp --qf '%{ARCH}' "$package")" = aarch64
    packages+=("$package")
done
if ((provider_count != 1 || data_count != 1)); then
    echo 'error: expected one provider RPM and one matching data RPM' >&2
    exit 1
fi
test "$(rpm -qp --qf '%{VERSION}-%{RELEASE}' "${packages[0]}")" = \
     "$(rpm -qp --qf '%{VERSION}-%{RELEASE}' "${packages[1]}")"
cp "${packages[@]}" /output/rpms/
rpm -qp --qf '%{NAME} %{VERSION}-%{RELEASE} %{ARCH}\n' "${packages[@]}" \
    > /output/rpm-metadata.log
