#!/usr/bin/env bash
# Stage a self-contained directory for Snail's two executables and archive it.
# Qt 6 / Qt WebEngine / QtKeychain and the ALSA runtime are expected to be
# installed on the target system (use your distribution's packages or bundle
# them separately with linuxdeploy/Flatpak for redistribution).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD_DIR="${1:-build/release}"
STAGE_NAME="snail-linux-x64"
STAGE="${ROOT}/dist/${STAGE_NAME}"

cd "${ROOT}"
if [[ ! -x "${BUILD_DIR}/bin/snail" || ! -x "${BUILD_DIR}/bin/snail-engine" ]]; then
    echo "Build artifacts missing. Run: cmake --build ${BUILD_DIR}" >&2
    exit 1
fi

rm -rf "${STAGE}"
mkdir -p "${STAGE}"
cmake --install "${BUILD_DIR}" --prefix "${STAGE}"
cp LICENSE THIRD_PARTY_NOTICES.md README.md "${STAGE}/"

# Install names have no extension on Linux; verify both are present together.
test -x "${STAGE}/snail"
test -x "${STAGE}/snail-engine"

tar -C "${ROOT}/dist" -czf "${ROOT}/dist/${STAGE_NAME}.tar.gz" "${STAGE_NAME}"
echo "Packaged: dist/${STAGE_NAME}.tar.gz"
