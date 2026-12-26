#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Downloads SDL3 for Android, as its authors build it, into android/app/libs/ (not tracked by Git).
# Same version as in cmake/Dependencies.cmake.
# Usage: ./scripts/fetch-sdl-android.sh

set -euo pipefail

VERSION="3.4.22"
URL="https://github.com/libsdl-org/SDL/releases/download/release-${VERSION}/SDL3-devel-${VERSION}-android.zip"
SHA256="803fe14168ce74c638b16a1188d845e893cc52f934795af4cd934861907c3907"
LIBS_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/android/app/libs"
library="SDL3-${VERSION}.aar"

if [[ -f "${LIBS_DIR}/${library}" ]]; then
    echo "${library} already present."
    exit 0
fi

tmp_dir="$(mktemp -d)"
trap 'rm -rf "${tmp_dir}"' EXIT

echo "Downloading ${URL}"
curl -fL --retry 3 --silent --show-error -o "${tmp_dir}/sdl.zip" "${URL}"
actual="$( (sha256sum "${tmp_dir}/sdl.zip" 2>/dev/null || shasum -a 256 "${tmp_dir}/sdl.zip") | cut -d ' ' -f 1)"
if [[ "${actual}" != "${SHA256}" ]]; then
    echo "SHA-256 mismatch: expected ${SHA256}, got ${actual}" >&2
    exit 1
fi

(cd "${tmp_dir}" && cmake -E tar xf sdl.zip)
mkdir -p "${LIBS_DIR}"
rm -f "${LIBS_DIR}"/SDL3-*.aar
mv "${tmp_dir}/${library}" "${LIBS_DIR}/"
echo "${library} installed in ${LIBS_DIR}."
