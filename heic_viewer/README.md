# HEIC Viewer

A minimal wxWidgets desktop app that opens and displays `.heic` and `.heif` images using `libheif`.

## Requirements

- wxWidgets 3.x
- libheif development headers and libraries
- CMake 3.16+
- A C++17 compiler

On Debian or Ubuntu, install the dependencies with:

```bash
sudo apt update
sudo apt install cmake g++ pkg-config libwxgtk3.2-dev libheif-dev
```

## Build

```bash
cmake -S . -B build
cmake --build build
```

## Run

```bash
./build/heic_viewer
```

## Notes

- The app supports HEIC/HEIF decoding through `libheif`.
- Other image formats can be added later, but the current implementation is focused on the HEIC path.
