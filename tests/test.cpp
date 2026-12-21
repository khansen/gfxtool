#include <algorithm>
#include <cassert>
#include <cstring>
#include <stdexcept>
#include <vector>

using BYTE = unsigned char;
using Bytes = std::vector<BYTE>;
using Exception = std::runtime_error;
constexpr int BI_RGB = 0, BI_RLE8 = 1;
struct Tiles { Bytes chr, names; };
struct TForm1 {
    struct { int biWidth, biHeight, biCompression; } InfoHeader{};
    struct { int bfOffBits; } FileHeader{};
    struct { void *bmptr; } Bmp{};
    int FileSize;
    BYTE *FilePtr;
    BYTE NameTable[64 * 64]{};
    BYTE GetBP(BYTE *, int);
    void DecompressBitmap();
    Tiles convert(BYTE *);
    Tiles convert2001(BYTE *);
};

#include "../build/methods.inc"

Bytes decode(int mode, const Bytes &commands) {
    TForm1 form{};
    // Include a gap between the palette and pixel data.
    form.FileHeader.bfOffBits = 1082;
    Bytes file(form.FileHeader.bfOffBits + commands.size(), 0xcc);
    std::copy(commands.begin(), commands.end(), file.begin() + form.FileHeader.bfOffBits);
    Bytes image(64, 0xaa);
    form.FilePtr = file.data();
    form.FileSize = static_cast<int>(file.size());
    form.InfoHeader = {8, 8, mode};
    form.Bmp.bmptr = image.data();
    form.DecompressBitmap();
    return image;
}

void testBitmap() {
    Bytes raw(64);
    for (int i = 0; i < 64; ++i) raw[i] = i;
    auto pixels = decode(BI_RGB, raw);
    for (int i = 0; i < 64; ++i) assert(pixels[i] == raw[56 - (i / 8) * 8 + i % 8]);

    // Short first row, odd-length literal with padding, then a delta and a run.
    pixels = decode(BI_RLE8, {3, 9, 0, 0, 0, 3, 1, 2, 3, 0xcc, 0, 2, 2, 1, 3, 7, 0, 1});
    Bytes expected(64);
    expected[56] = expected[57] = expected[58] = 9;
    expected[48] = 1;
    expected[49] = 2;
    expected[50] = 3;
    expected[45] = expected[46] = expected[47] = 7;
    assert(pixels == expected);

    for (const auto &bad : {Bytes{9, 1}, Bytes{0, 3, 1, 2}, Bytes{0, 2, 0, 8}, Bytes{8, 3}}) {
        try {
            decode(BI_RLE8, bad);
            assert(false);
        } catch (const Exception &) {}
    }
}

void testNumbering() {
    TForm1 form{};
    form.InfoHeader = {24, 8, BI_RGB};
    Bytes pixels(24 * 8);
    // Two identical tiles followed by a blank tile.
    for (int x = 0; x < 16; ++x) pixels[x] = x & 3;
    auto current = form.convert(pixels.data());
    assert(current.names == Bytes({0, 0, 1}));
    assert(current.chr.size() == 32);
    assert(current.chr[0] == 0x55 && current.chr[8] == 0x33);

    auto earlier = form.convert2001(pixels.data());
    assert(earlier.names == Bytes({1, 1, 0}));
    assert(earlier.chr.size() == 32);
    assert(std::equal(current.chr.begin(), current.chr.begin() + 16, earlier.chr.begin() + 16));
    assert(std::all_of(earlier.chr.begin(), earlier.chr.begin() + 16, [](BYTE b) { return b == 0; }));
}

void testTileLimit() {
    TForm1 form{};
    form.InfoHeader = {32 * 8, 9 * 8, BI_RGB};
    Bytes pixels(256 * 72);
    for (int tile = 0; tile < 256; ++tile) {
        int offset = (tile / 32) * 8 * 256 + (tile % 32) * 8;
        for (int i = 0; i < 8; ++i) pixels[offset + i] = (tile >> i) & 1;
    }
    auto tiles = form.convert(pixels.data());
    assert(tiles.names[255] == 255 && tiles.names[256] == 0);
    pixels[64 * 256] = 2;
    try {
        form.convert(pixels.data());
        assert(false);
    } catch (const Exception &) {}
}

int main() {
    testBitmap();
    testNumbering();
    testTileLimit();
}
