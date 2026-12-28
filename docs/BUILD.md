# Build

Needed: Qt 6.10 or later (base, declarative, webengine, svg), a C++20 compiler, CMake, Ninja, Rust and Cargo.
Developed with Qt 6.12.1, GCC 16.2 and Rust 1.101.

```sh
# Arch, CachyOS
sudo pacman -S --needed qt6-base qt6-declarative qt6-webengine qt6-svg qt6-wayland cmake ninja rust gcc
```

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
build/app/aether
sudo cmake --install build      # optional
```

The first build downloads the Rust packages named in `filtering/rust-engine/Cargo.lock`.

The same sources give the same program, wherever they lie, if `SOURCE_DATE_EPOCH` and the tools are the same. `makepkg` sets it.
libsecret (passwords) and OpenSSL (checking updates) are optional; without them the browser says so.

## Tests

```sh
ctest --test-dir build -j5 --output-on-failure
AETHER_SHOTS=/some/dir ctest --test-dir build -R app    # keeps screenshots
```

The `app-*` tests run the complete browser offscreen against a local web server, with real mouse and
key events. They use temporary directories, never your profile. Set `AETHER_TEST_ON_SCREEN=1` and
`QT_QPA_PLATFORM` to watch one, run directly as `build/tests/tst_app`.

`scripts/benchmark.py` measures start, memory and idle load in about half a minute. Its windows open on
the current display.
