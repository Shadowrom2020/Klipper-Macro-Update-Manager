# Klipper Macro Update Manager

Cross-platform desktop application for creating, validating, versioning, and publishing Klipper macro bundles.

## Highlights

- C++20 + Qt 6 desktop application (Linux, Windows, macOS)
- SQLite storage with compatible database path
- Native credential storage integration
- Klipper-aware macro editor and validation engine
- Import/export for macro files and manifests
- Own categories and macro order: arrange the project tree by drag and drop,
  Alt+Up/Alt+Down or its context menu; the order is used for the manifest and
  the exported macros.cfg
- Manifests compatible with the FreeDi macro updater (see below)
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

## Tests

Run all tests with CTest:

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Run a single test target:

```bash
ctest --test-dir build -R kmm-project-manager-test --output-on-failure
```

### Scoped Coverage (core + persistence)

Install `gcovr`, then configure a coverage build and run the scoped coverage target:

```bash
cmake -B build-coverage -G Ninja -DCMAKE_BUILD_TYPE=Debug -DKMM_ENABLE_COVERAGE=ON
cmake --build build-coverage --parallel
cmake --build build-coverage --target coverage-core-persistence
```

The `coverage-core-persistence` target runs tests and fails if line coverage for
`src/core` and `src/persistence` drops below 80%.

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

## Manifest Fields for the FreeDi Macro Updater

Besides `macro_name`, `version`, `source_file`, `file`, `category` and
`description`, every published manifest entry carries the fields the
FreeDi macro updater relies on:

| Field | Meaning |
|---|---|
| `type` | `gcode_macro` or `delayed_gcode` |
| `checksum_sha256` | sha256 of the normalised macro text |
| `previous_checksums` | earlier official texts; a printer text matching none of them counts as locally modified |
| `min_freedi` | lowest FreeDi version the text works with ("Min. FreeDi" in the properties panel) |

Checksum and section rule live in `src/core/MacroText.cpp` and must match the
updater (`freedi_updater/macro_parser.py`). "Sync from GitHub" remembers each
macro as it stands in the repository; when publishing, a changed text gets a
new version and its old checksum moves to `previous_checksums`, an unchanged
text keeps both. Sync from GitHub before editing, so this state is current.

## Legacy Python Version

The previous Python codebase is available in `legacy/` for migration reference and historical context.

## License

This project is licensed under the GNU Affero General Public License v3.0.

See [LICENSE](LICENSE) for the full license text.
