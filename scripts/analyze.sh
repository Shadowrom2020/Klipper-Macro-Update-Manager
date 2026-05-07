#!/usr/bin/env bash
set -euo pipefail

BUILD_DIR="${1:-build}"

if ! command -v cmake >/dev/null 2>&1; then
    echo "cmake is required."
    exit 1
fi

if ! command -v clang-tidy >/dev/null 2>&1; then
    echo "clang-tidy is required."
    echo "Install on Arch/CachyOS: sudo pacman -S --needed clang"
    exit 1
fi

if ! command -v cppcheck >/dev/null 2>&1; then
    echo "cppcheck is required."
    echo "Install on Arch/CachyOS: sudo pacman -S --needed cppcheck"
    exit 1
fi

if [[ ! -f "${BUILD_DIR}/compile_commands.json" ]]; then
    echo "Generating compile_commands.json in ${BUILD_DIR}..."
    cmake -B "${BUILD_DIR}" -S . -DCMAKE_BUILD_TYPE=Debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
fi

# clang-tidy parses translation units directly. If a .cpp includes a generated
# *.moc file, ensure AUTOMOC has produced it before analysis.
echo "Generating Qt AUTOGEN artifacts..."
cmake --build "${BUILD_DIR}" --target klipper-macro-manager_autogen

mapfile -t FILES < <(find src -type f \( -name '*.h' -o -name '*.cpp' \) | sort)

if [[ "${#FILES[@]}" -eq 0 ]]; then
    echo "No C++ source files found under src/."
    exit 0
fi

# Some distros inject GCC-only flags into compile_commands that clang-tidy cannot parse.
# Use a sanitized copy for clang-tidy while leaving the real build database untouched.
TIDY_DB_DIR="${BUILD_DIR}/clang-tidy-db"
mkdir -p "${TIDY_DB_DIR}"
sed 's/-mno-direct-extern-access//g' "${BUILD_DIR}/compile_commands.json" > "${TIDY_DB_DIR}/compile_commands.json"

echo "Running clang-tidy..."
clang-tidy -p "${TIDY_DB_DIR}" "${FILES[@]}"

echo "Running cppcheck..."
cppcheck \
  --std=c++20 \
  --language=c++ \
  --enable=warning,performance,portability \
  --error-exitcode=1 \
  --inline-suppr \
  --library=qt \
  --suppress=missingIncludeSystem \
  --suppress=unknownMacro \
  -Dsignals=public \
  -Dslots= \
  -Demit= \
  -DQ_OBJECT= \
  -I src \
  src

echo "Static analysis passed."
