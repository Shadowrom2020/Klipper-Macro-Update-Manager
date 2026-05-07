#!/usr/bin/env bash
# build-macos.sh — build KlipperMacroUpdateManager on macOS
# Requires: Xcode command-line tools, Homebrew, Qt6 (brew install qt6 sqlite3)
# Usage: ./scripts/build-macos.sh [--release] [--package]
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_TYPE="Debug"
PACKAGE=0

for arg in "$@"; do
    case "$arg" in
        --release) BUILD_TYPE="Release" ;;
        --package) PACKAGE=1 ;;
    esac
done

echo "=== KlipperMacroUpdateManager macOS Build ==="
echo "    Build type : ${BUILD_TYPE}"

# Locate Qt6 installed via Homebrew
QT6_PREFIX="$(brew --prefix qt@6 2>/dev/null || brew --prefix qt 2>/dev/null)"
if [[ -z "${QT6_PREFIX:-}" ]]; then
    echo "ERROR: Qt6 not found via Homebrew."
    echo "Install with: brew install qt6 sqlite3"
    exit 1
fi

BUILD_DIR="${ROOT_DIR}/build"
cmake -B "${BUILD_DIR}" \
      -G Ninja \
      -DCMAKE_BUILD_TYPE="${BUILD_TYPE}" \
      -DCMAKE_PREFIX_PATH="${QT6_PREFIX}" \
      -DCMAKE_INSTALL_PREFIX="${BUILD_DIR}/install" \
      -S "${ROOT_DIR}"

cmake --build "${BUILD_DIR}" --parallel

echo ""
echo "Binary: ${BUILD_DIR}/klipper-macro-manager"

if [[ "${PACKAGE}" -eq 1 ]]; then
    echo ""
    echo "=== Creating macOS App Bundle ==="
    "${QT6_PREFIX}/bin/macdeployqt" "${BUILD_DIR}/klipper-macro-manager.app" -dmg
    echo "DMG: ${BUILD_DIR}/klipper-macro-manager.dmg"
fi
