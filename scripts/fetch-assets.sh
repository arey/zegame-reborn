#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Downloads the original ZeGame v1.75 game data into assets/ (not tracked by Git).
# Usage: ./scripts/fetch-assets.sh [--force]

set -euo pipefail

URL="https://github.com/arey/zegame/releases/download/v1.75/ZeGame-v1.75.zip"
SHA256="c0d77c2c9f221c15f93e546da9474bd04db39300b12890728f4509b80d5fce11"
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ASSETS_DIR="${REPO_ROOT}/assets"
REQUIRED=(
    PakAnims.zgp PakGui.zgp PakSound.zgp PakTiles.zgp PakWorld.zgp
    Levels/new.niv Levels/Milia.niv Levels/big.niv
    Muzik/plaine.mp3 Muzik/machines.mp3
    ZeGame.ini
)

force=0
case "${1:-}" in
    "") ;;
    --force) force=1 ;;
    *) echo "Usage: $0 [--force]" >&2; exit 2 ;;
esac

missing_assets() {
    local file
    for file in "${REQUIRED[@]}"; do
        [[ -f "${ASSETS_DIR}/${file}" ]] || echo "${file}"
    done
}

sha256_of() {
    if command -v sha256sum >/dev/null 2>&1; then
        sha256sum "$1" | cut -d ' ' -f 1
    else
        shasum -a 256 "$1" | cut -d ' ' -f 1
    fi
}

if [[ "${force}" -eq 0 && -z "$(missing_assets)" ]]; then
    echo "Assets already present in ${ASSETS_DIR} (use --force to download them again)."
    exit 0
fi

tmp_dir="$(mktemp -d)"
trap 'rm -rf "${tmp_dir}"' EXIT
archive="${tmp_dir}/ZeGame-v1.75.zip"

echo "Downloading ${URL}"
curl -fL --retry 3 --silent --show-error -o "${archive}" "${URL}"

actual="$(sha256_of "${archive}")"
if [[ "${actual}" != "${SHA256}" ]]; then
    echo "SHA-256 mismatch: expected ${SHA256}, got ${actual}" >&2
    exit 1
fi

# CMake is needed anyway, whereas Git Bash on Windows no longer comes with unzip.
mkdir "${tmp_dir}/data"
(cd "${tmp_dir}/data" && cmake -E tar xf ../ZeGame-v1.75.zip)
rm -rf "${tmp_dir}/data/__MACOSX" "${tmp_dir}/data/ZeGame.exe"
mkdir -p "${ASSETS_DIR}"
cp -R "${tmp_dir}/data/." "${ASSETS_DIR}/"

missing="$(missing_assets)"
if [[ -n "${missing}" ]]; then
    echo "Missing assets after extraction:" >&2
    echo "${missing}" >&2
    exit 1
fi

echo "${#REQUIRED[@]} required assets installed in ${ASSETS_DIR}."
