# PDF Target Compressor (C++17)

A command-line PDF compressor that searches for an output closest to a requested
file size. It first attempts lossless QPDF optimization, then tests Ghostscript
image downsampling and JPEG quality settings.

## Requirements (Ubuntu/Debian)

```bash
sudo apt update
sudo apt install g++ qpdf ghostscript
```

Check the tools:

```bash
g++ --version
qpdf --version
gs --version
```

## Build

```bash
g++ -std=c++17 -O2 -Wall -Wextra -pedantic pdf_compressor.cpp -o pdfcompress
```

## Run

```bash
./pdfcompress input.pdf 2MB
./pdfcompress input.pdf 750KB output.pdf
```

Supported target units: `B`, `KB`, `KiB`, `MB`, `MiB`, `GB`, `GiB`.
`KB`/`MB` use decimal units; `KiB`/`MiB` use powers of 1024.

If no output path is supplied, the program creates
`<input-name>_compressed.pdf` beside the input.

## Algorithm

1. Retain the original as a candidate.
2. Run QPDF with stream compression and object streams (lossless structural
   optimization).
3. If the exact target size has not been found, generate Ghostscript candidates
   across a grid of image resolutions and JPEG quality values.
4. Select the candidate with the smallest absolute byte difference from target.
   Ties prefer lossless output, then higher DPI and higher JPEG quality.

The program does not pad files to force an exact byte count. If the requested
size is not achievable with the tested settings, it reports the closest result.

## Important limitations

- This starter version targets Linux/macOS POSIX shells. It intentionally stops
  at compile time on Windows; Windows process launching needs a `CreateProcess`
  implementation (or a carefully adapted command runner).
- Ghostscript generally preserves text and vector objects while recompressing
  raster images, but complex PDFs can change in appearance or structure.
- Forms, annotations, digital signatures, bookmarks, embedded files, layers,
  accessibility structure, and unusual color profiles should be tested on
  representative documents. Rewriting a digitally signed PDF invalidates its
  existing signature.
- Lossy candidates may reduce image quality. Review the output before relying
  on it for archival, legal, medical, or print workflows.
- This is a grid search, not a mathematical guarantee of the globally closest
  possible PDF. Expanding the DPI/quality grid can improve the search at the
  cost of runtime.
