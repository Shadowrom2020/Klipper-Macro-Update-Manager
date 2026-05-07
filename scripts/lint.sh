#!/usr/bin/env bash
set -euo pipefail

MODE="check"
STRICT=0
for arg in "$@"; do
    case "$arg" in
        --fix) MODE="fix" ;;
        --strict) STRICT=1 ;;
    esac
done

if ! command -v clang-format >/dev/null 2>&1; then
    echo "clang-format is required."
    echo "Install on Arch/CachyOS: sudo pacman -S --needed clang"
    exit 1
fi

mapfile -t FILES < <(find src -type f \( -name '*.h' -o -name '*.cpp' \) | sort)

if [[ "${#FILES[@]}" -eq 0 ]]; then
    echo "No C++ source files found under src/."
    exit 0
fi

if [[ "$MODE" == "fix" ]]; then
    echo "Formatting ${#FILES[@]} files with clang-format..."
    clang-format -i "${FILES[@]}"
    echo "Formatting complete."
else
    echo "Checking formatting for ${#FILES[@]} files..."
    if clang-format --dry-run --Werror "${FILES[@]}"; then
        echo "Formatting check passed."
    else
        echo "Formatting issues found. Run ./scripts/lint.sh --fix"
        if [[ "$STRICT" -eq 1 ]]; then
            exit 1
        fi
    fi
fi
