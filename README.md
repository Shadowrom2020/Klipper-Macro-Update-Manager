# Klipper Macro Update Manager

Cross-platform desktop application for creating, validating, versioning, and publishing Klipper macro bundles.

This repository now uses a modern C++20 + Qt 6 codebase at the repository root. The original Python/PySide implementation is preserved under `legacy/` for reference.

## Highlights

- C++20 + Qt 6 desktop application (Linux, Windows, macOS)
- SQLite storage with compatible database path
- Native credential storage integration
- Klipper-aware macro editor and validation engine
- Import/export for macro files and manifests
- GitHub PR workflow for publishing macro updates

## Repository Layout

```text
.
├── CMakeLists.txt
├── src/
│   ├── main.cpp
│   ├── core/
│   ├── github/
│   ├── persistence/
│   ├── platform/
│   └── ui/
├── resources/
├── scripts/
│   ├── build-linux.sh
│   ├── build-macos.sh
│   └── build-windows.bat
├── .github/workflows/
│   └── release.yml
└── legacy/
	├── src/
	├── tests/
	├── pyproject.toml
	└── packaging/
```

## Build From Source

### Requirements

- CMake 3.20+
- C++20-capable compiler (GCC, Clang, or MSVC)
- Qt 6 (Core, Gui, Widgets, Network)
- SQLite3 development headers
- Ninja (recommended)

### Linux

```bash
./scripts/build-linux.sh --release
```

Optional package build:

```bash
./scripts/build-linux.sh --release --package
```

Optional AppImage build:

```bash
./scripts/build-linux.sh --release --appimage
```

Build everything (binary + DEB + AppImage):

```bash
./scripts/build-linux.sh --release --package --appimage
```

Notes:

- AppImage packaging requires `linuxdeploy` in your `PATH`, or an executable
	`linuxdeploy-x86_64.AppImage` in the repository root.

### macOS

```bash
./scripts/build-macos.sh --release
```

### Windows

```bat
scripts\build-windows.bat --release
```

### Manual CMake

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

## Local Quality Checks

Run linting and static analysis before opening a PR:

```bash
# formatting check (non-blocking)
./scripts/lint.sh

# auto-format source files
./scripts/lint.sh --fix

# strict formatting check (returns non-zero on violations)
./scripts/lint.sh --strict

# clang-tidy + cppcheck
./scripts/analyze.sh build
```

## CI and Releases

GitHub Actions workflows:

- `.github/workflows/quality.yml`
  - Runs on PRs and pushes to `main`
  - Executes clang-format checks, clang-tidy, cppcheck, and a Debug build
- `.github/workflows/release.yml`
  - Builds Linux, Windows, and macOS artifacts
  - Publishes artifacts to GitHub Releases for version tags (`v*.*.*`)

## Data Compatibility

The application keeps using the same SQLite path as the previous implementation:

```text
~/.config/klipper-macro-manager/macro_manager.db
```

## Legacy Python Version

The previous Python codebase is available in `legacy/` for migration reference and historical context.

## License

This project is licensed under the GNU Affero General Public License v3.0.

See [LICENSE](LICENSE) for the full license text.
