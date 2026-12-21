# gfxtool

Open `gfxtool.bpr` to convert an indexed bitmap to NES pattern data
(`.CHR`) and a name table (`.NAM`). The converter uses the low two bits
of each palette index and reuses identical 8×8 tiles. Use a working copy
of the bitmap in a directory without dots. Conversion writes the output
files automatically and can replace files with the same names.

The Windows tool expects a bottom-up 8-bit BMP with a 40-byte information
header, 256 palette entries and uncompressed or RLE8 pixels. The image
must consist of complete 8×8 tiles. The name table holds 4096 entries,
each addressing one of at most 256 distinct tiles.

## Two versions

The root project comes from the 2003 copy. It assigns index zero to the
first tile it sees. The earlier source and form in `variants/2001/`
reserve tile zero for a blank tile. The remaining project files are
shared. To inspect the earlier project in C++Builder, copy the two files
over their counterparts in a separate checkout of the original import.

The [original import](https://github.com/khansen/gfxtool/tree/7745e63b5797a65cf59b73dfc0d6f395102dcce8)
keeps the project, sources, binary forms and resource file byte for byte.
The Windows project uses Borland C++Builder 3 and the VCL. Adjust the
local toolchain paths in the project file before building. Compiled
programs, IDE backups and external libraries are omitted.

## Portable tests

Use Make, Python 3 and a C++17 compiler on macOS or Linux.

```sh
make test
make sanitize
```

The tests check the project dependencies, binary form headers and event
handlers. They compile selected methods from the project sources with
test substitutes for platform APIs. The sanitizer build runs the same
tests with AddressSanitizer and UndefinedBehaviorSanitizer.

Synthetic bitmaps exercise bottom-up row order, RLE8 commands, short rows,
truncation, bitplanes, duplicate tiles and the one-byte tile limit. The
tests compile the conversion section of both versions and compare their
name tables. Windows file dialogs and on-screen drawing are outside the suite.
