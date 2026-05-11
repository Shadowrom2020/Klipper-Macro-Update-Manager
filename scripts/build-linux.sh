#!/usr/bin/env bash
# build-linux.sh — build KlipperMacroUpdateManager on Linux
# Usage: ./scripts/build-linux.sh [--release] [--package] [--appimage]
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_TYPE="Debug"
PACKAGE=0
APPIMAGE=0
LINUXDEPLOY_BIN=""
LINUXDEPLOY_PLUGIN_QT_BIN=""
APPIMAGETOOL_BIN=""
TOOLS_DIR="${ROOT_DIR}/tools/appimage"

for arg in "$@"; do
    case "$arg" in
        --release) BUILD_TYPE="Release" ;;
        --package) PACKAGE=1 ;;
        --appimage) APPIMAGE=1 ;;
    esac
done

download_file() {
    local url="$1"
    local out="$2"

    if command -v curl &>/dev/null; then
        curl -L --fail --progress-bar "$url" -o "$out"
    elif command -v wget &>/dev/null; then
        wget -q --show-progress "$url" -O "$out"
    else
        echo "ERROR: Need curl or wget to download AppImage tooling."
        echo "Install with: sudo apt-get install curl"
        exit 1
    fi
}

echo "=== KlipperMacroUpdateManager Linux Build ==="
echo "    Build type : ${BUILD_TYPE}"
echo "    Root       : ${ROOT_DIR}"
echo "    DEB        : ${PACKAGE}"
echo "    AppImage   : ${APPIMAGE}"

# ── Dependency check ──────────────────────────────────────────────────────────
missing=()
for cmd in cmake ninja pkg-config; do
    command -v "$cmd" &>/dev/null || missing+=("$cmd")
done

# Qt6 via qmake or cmake find
if ! pkg-config --exists Qt6Core 2>/dev/null && \
   ! command -v qmake6 &>/dev/null && \
   ! cmake -P /dev/null 2>&1 | grep -q "Qt6"; then
    echo "  WARNING: Qt6 not found via pkg-config; CMake will attempt to locate it."
fi

if [[ "${APPIMAGE}" -eq 1 ]] && ! pkg-config --exists Qt6WaylandClient 2>/dev/null; then
    echo "  WARNING: Qt6 Wayland support is not installed; AppImage may fall back to xcb or lack native Wayland."
    echo "           Install with: sudo apt-get install qt6-wayland-dev"
fi

if [[ "${#missing[@]}" -gt 0 ]]; then
    echo "ERROR: Missing required tools: ${missing[*]}"
    echo "Install with: sudo apt-get install cmake ninja-build pkg-config qt6-base-dev libsecret-1-dev libsqlite3-dev"
    exit 1
fi

if [[ "${APPIMAGE}" -eq 1 ]]; then
    mkdir -p "${TOOLS_DIR}"

    if command -v linuxdeploy &>/dev/null; then
        LINUXDEPLOY_BIN="linuxdeploy"
    elif [[ -x "${ROOT_DIR}/linuxdeploy-x86_64.AppImage" ]]; then
        LINUXDEPLOY_BIN="${ROOT_DIR}/linuxdeploy-x86_64.AppImage"
    elif [[ -x "${SCRIPT_DIR}/linuxdeploy-x86_64.AppImage" ]]; then
        LINUXDEPLOY_BIN="${SCRIPT_DIR}/linuxdeploy-x86_64.AppImage"
    else
        LINUXDEPLOY_BIN="${TOOLS_DIR}/linuxdeploy-x86_64.AppImage"
        if [[ ! -x "${LINUXDEPLOY_BIN}" ]]; then
            echo "Downloading linuxdeploy..."
            download_file \
                "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage" \
                "${LINUXDEPLOY_BIN}"
            chmod +x "${LINUXDEPLOY_BIN}"
        fi
    fi

    # linuxdeploy-plugin-qt (needed to bundle Qt runtime)
    if command -v linuxdeploy-plugin-qt &>/dev/null; then
        LINUXDEPLOY_PLUGIN_QT_BIN="linuxdeploy-plugin-qt"
    elif [[ -x "${TOOLS_DIR}/linuxdeploy-plugin-qt-x86_64.AppImage" ]]; then
        LINUXDEPLOY_PLUGIN_QT_BIN="${TOOLS_DIR}/linuxdeploy-plugin-qt-x86_64.AppImage"
    else
        LINUXDEPLOY_PLUGIN_QT_BIN="${TOOLS_DIR}/linuxdeploy-plugin-qt-x86_64.AppImage"
        echo "Downloading linuxdeploy Qt plugin..."
        download_file \
            "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage" \
            "${LINUXDEPLOY_PLUGIN_QT_BIN}"
        chmod +x "${LINUXDEPLOY_PLUGIN_QT_BIN}"
    fi

    if [[ "${LINUXDEPLOY_PLUGIN_QT_BIN}" != "linuxdeploy-plugin-qt" ]]; then
        ln -sf "${LINUXDEPLOY_PLUGIN_QT_BIN}" "${TOOLS_DIR}/linuxdeploy-plugin-qt"
        chmod +x "${TOOLS_DIR}/linuxdeploy-plugin-qt"
    fi

    # appimagetool (required by linuxdeploy --output appimage)
    if command -v appimagetool &>/dev/null; then
        APPIMAGETOOL_BIN="$(command -v appimagetool)"
    elif [[ -x "${TOOLS_DIR}/appimagetool-x86_64.AppImage" ]]; then
        APPIMAGETOOL_BIN="${TOOLS_DIR}/appimagetool-x86_64.AppImage"
    else
        APPIMAGETOOL_BIN="${TOOLS_DIR}/appimagetool-x86_64.AppImage"
        echo "Downloading appimagetool..."
        download_file \
            "https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage" \
            "${APPIMAGETOOL_BIN}"
        chmod +x "${APPIMAGETOOL_BIN}"
    fi

    if [[ "${APPIMAGETOOL_BIN}" != "$(command -v appimagetool 2>/dev/null || true)" ]]; then
        ln -sf "${APPIMAGETOOL_BIN}" "${TOOLS_DIR}/appimagetool"
        chmod +x "${TOOLS_DIR}/appimagetool"
    fi
fi

# ── Configure ─────────────────────────────────────────────────────────────────
BUILD_DIR="${ROOT_DIR}/build"

# Reusing a build directory with a different generator fails. If the existing
# cache is not Ninja-based, move this run to a dedicated Ninja build folder.
if [[ -f "${BUILD_DIR}/CMakeCache.txt" ]]; then
    cached_generator="$(sed -n 's/^CMAKE_GENERATOR:INTERNAL=//p' "${BUILD_DIR}/CMakeCache.txt" | head -1)"
    if [[ -n "${cached_generator}" && "${cached_generator}" != "Ninja" ]]; then
        echo "NOTICE: Existing ${BUILD_DIR} uses generator '${cached_generator}'."
        BUILD_DIR="${ROOT_DIR}/build-ninja"
        echo "        Using ${BUILD_DIR} for this script run."
    fi
fi

cmake -B "${BUILD_DIR}" \
      -G Ninja \
      -DCMAKE_BUILD_TYPE="${BUILD_TYPE}" \
      -DCMAKE_INSTALL_PREFIX="${BUILD_DIR}/install" \
      -S "${ROOT_DIR}"

# ── Compile ───────────────────────────────────────────────────────────────────
cmake --build "${BUILD_DIR}" --parallel

echo ""
echo "Binary: ${BUILD_DIR}/klipper-macro-manager"

# ── Optional: create DEB package ─────────────────────────────────────────────
if [[ "${PACKAGE}" -eq 1 ]]; then
    echo ""
    echo "=== Packaging ==="

    if ! command -v dpkg &>/dev/null; then
        if [[ "${APPIMAGE}" -eq 1 ]]; then
            echo "WARNING: dpkg not found; skipping DEB package generation and continuing with AppImage."
            PACKAGE=0
        else
            echo "ERROR: dpkg not found; cannot generate DEB package."
            echo "Install with: sudo apt-get install dpkg"
            exit 1
        fi
    fi

    if [[ "${PACKAGE}" -eq 1 ]]; then
    cmake --build "${BUILD_DIR}" --target install
    cd "${BUILD_DIR}"
        if ! cpack -G DEB; then
            if [[ "${APPIMAGE}" -eq 1 ]]; then
                echo "WARNING: DEB packaging failed; continuing with AppImage."
                PACKAGE=0
            else
                echo "ERROR: DEB packaging failed."
                exit 1
            fi
        else
            echo "Package: $(ls "${BUILD_DIR}"/*.deb 2>/dev/null | head -1)"
        fi
    fi
fi

# ── Optional: create AppImage ───────────────────────────────────────────────
if [[ "${APPIMAGE}" -eq 1 ]]; then
    echo ""
    echo "=== AppImage Packaging ==="

    APPDIR="${BUILD_DIR}/AppDir"
    APP_ID="org.klippervault.MacroUpdateManager"

    rm -rf "${APPDIR}"
    cmake --install "${BUILD_DIR}" --prefix "${APPDIR}/usr"

    # Desktop file currently references Icon=klipper-macro-manager, while install
    # renames the icon to org.klippervault.MacroUpdateManager.png.
    # Provide a compatibility filename so linuxdeploy can resolve the icon.
    ICON_DIR="${APPDIR}/usr/share/icons/hicolor/256x256/apps"
    if [[ -f "${ICON_DIR}/org.klippervault.MacroUpdateManager.png" && \
          ! -f "${ICON_DIR}/klipper-macro-manager.png" ]]; then
        cp "${ICON_DIR}/org.klippervault.MacroUpdateManager.png" \
           "${ICON_DIR}/klipper-macro-manager.png"
    fi

    # Ensure AppRun exists for AppImage execution.
    cp "${ROOT_DIR}/scripts/AppRun" "${APPDIR}/AppRun"
    chmod +x "${APPDIR}/AppRun"

    # Use extracted-run mode for downloaded AppImages to avoid FUSE dependency.
    # Disable stripping because linuxdeploy's bundled strip can fail on newer RELR-enabled libs.
    APPIMAGE_EXTRACT_AND_RUN=1 \
    NO_STRIP=1 \
    PATH="${TOOLS_DIR}:${PATH}" \
    QMAKE="$(command -v qmake6 || command -v qmake || true)" \
    EXTRA_QT_MODULES="waylandclient" \
    ARCH=x86_64 "${LINUXDEPLOY_BIN}" \
        --appdir "${APPDIR}" \
        --desktop-file "${APPDIR}/usr/share/applications/${APP_ID}.desktop" \
        --icon-file "${APPDIR}/usr/share/icons/hicolor/256x256/apps/${APP_ID}.png" \
        --plugin qt \
        --output appimage

    appimage_path="$(ls -t "${BUILD_DIR}"/*.AppImage "${ROOT_DIR}"/*.AppImage 2>/dev/null | head -1 || true)"
    if [[ -n "${appimage_path}" ]]; then
        if [[ "$(dirname "${appimage_path}")" != "${BUILD_DIR}" ]]; then
            target_path="${BUILD_DIR}/$(basename "${appimage_path}")"
            mv -f "${appimage_path}" "${target_path}"
            appimage_path="${target_path}"
        fi
        echo "AppImage: ${appimage_path}"
    else
        echo "WARNING: AppImage build completed but no .AppImage file was found in ${BUILD_DIR}."
    fi
fi
