//---------------------------------------------------------------------------
#include <vcl.h>
#include <stdlib.h>
#pragma hdrstop

#include "bmp256.h"
#include "nesgfx.h"
//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TForm1 *Form1;
//---------------------------------------------------------------------------
__fastcall TForm1::TForm1(TComponent* Owner)
    : TForm(Owner)
{
}
//---------------------------------------------------------------------------

void __fastcall TForm1::Exit1Click(TObject *Sender)
{
Application->Terminate();
}
//---------------------------------------------------------------------------

void __fastcall TForm1::Open1Click(TObject *Sender)
{
if (OpenDialog1->Execute() == false)
    return;
if (OpenDialog1->FileName.Length() > (int)sizeof(FileName) - 5)
    throw Exception("The bitmap filename is too long.");
if (BmpLoaded)
    {
    GlobalFree(FilePtr);
    DeleteObject(Bmp.bmhnd);
    BmpLoaded = false;
    }

strcpy(FileName, OpenDialog1->FileName.c_str());

// Open file

FileHandle = CreateFile(FileName,
                        GENERIC_READ,
                        NULL,
                        NULL,
                        OPEN_EXISTING,
                        FILE_ATTRIBUTE_NORMAL,
                        NULL);
if (FileHandle == INVALID_HANDLE_VALUE)
    {
    Application->MessageBox("Could not open the specified file.", "Error message", MB_OK);
    return;
    }

// Retrieve filesize

FileSize = GetFileSize(FileHandle, NULL);
if (FileSize < 14 + 40 + 4*256)
    {
    CloseHandle(FileHandle);
    throw Exception("Incomplete bitmap header or palette.");
    }

FilePtr = (BYTE *)GlobalAlloc(GMEM_FIXED, FileSize);
if (FilePtr == NULL)
    {
    CloseHandle(FileHandle);
    throw Exception("Could not allocate memory for file.");
    }

// Read contents of file

unsigned long NumBytes;
BOOL readOK = ReadFile(FileHandle,
        FilePtr,
        FileSize,
        &NumBytes,
        NULL);
CloseHandle(FileHandle);
if (!readOK || NumBytes != (unsigned long)FileSize)
    {
    GlobalFree(FilePtr);
    throw Exception("Could not read the bitmap.");
    }

memcpy((void *)&FileHeader, FilePtr, 14);
memcpy((void *)&InfoHeader, &FilePtr[14], 40);

if (FileHeader.bfType != 0x4D42 || InfoHeader.biSize != 40
    || InfoHeader.biBitCount != 8 || InfoHeader.biPlanes != 1
    || (InfoHeader.biCompression != BI_RGB && InfoHeader.biCompression != BI_RLE8)
    || FileHeader.bfOffBits < 14 + 40 + 4*256 || FileHeader.bfOffBits > (DWORD)FileSize
    || InfoHeader.biWidth <= 0 || InfoHeader.biHeight <= 0
    || (InfoHeader.biWidth & 7) || (InfoHeader.biHeight & 7)
    || (InfoHeader.biWidth / 8) > (int)sizeof(NameTable) / (InfoHeader.biHeight / 8))
    {
    GlobalFree(FilePtr);
    throw Exception("Expected an 8-bit bitmap of up to 4096 complete 8x8 tiles.");
    }

// Set up bitmap header

Bmp.bminfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
Bmp.bminfo.bmiHeader.biWidth = InfoHeader.biWidth;
Bmp.bminfo.bmiHeader.biHeight = -InfoHeader.biHeight;
Bmp.bminfo.bmiHeader.biPlanes = 1;
Bmp.bminfo.bmiHeader.biBitCount = 8;
Bmp.bminfo.bmiHeader.biCompression = BI_RGB;
Bmp.bminfo.bmiHeader.biSizeImage = 0;
Bmp.bminfo.bmiHeader.biClrUsed = 0;
Bmp.bminfo.bmiHeader.biClrImportant = 0;

// Create bitmap

HDC dc = GetDC(Form1->Handle);
Bmp.bmhnd = CreateDIBSection(dc,
                                (BITMAPINFO *)&Bmp.bminfo,
                                DIB_RGB_COLORS,
                                &Bmp.bmptr,
                                NULL,
                                NULL);

ReleaseDC(Form1->Handle, dc);
if (!Bmp.bmhnd)
    {
    GlobalFree(FilePtr);
    throw Exception("Could not create the bitmap.");
    }
BmpLoaded = true;
memcpy((void *)Bmp.bminfo.bmiColors, (void *)&FilePtr[40+14], 4*256);

// Decode bitmap

DecompressBitmap();

// Reduce to 2-bit -----------------------------------------------------------

BYTE r, g, b, rdiff, gdiff, bdiff, bestcol;
int bestdiff, bmpos, totdiff;
PalMapTable[0] = 0;
PalMapTable[1] = 1;
PalMapTable[2] = 2;
PalMapTable[3] = 3;
for (int i=4; i<256; i++)
    {
    bestdiff = 768;
    r = Bmp.bminfo.bmiColors[i].rgbRed;
    g = Bmp.bminfo.bmiColors[i].rgbGreen;
    b = Bmp.bminfo.bmiColors[i].rgbBlue;
    for (int j=0; j<4; j++)
        {   // try to match color with entries 0, 1, 2, 3
        rdiff = (BYTE)abs(r - Bmp.bminfo.bmiColors[j].rgbRed);
        gdiff = (BYTE)abs(g - Bmp.bminfo.bmiColors[j].rgbGreen);
        bdiff = (BYTE)abs(b - Bmp.bminfo.bmiColors[j].rgbBlue);
        totdiff = rdiff + gdiff + bdiff;
        if (totdiff < bestdiff)
            {
            bestcol = (BYTE)j;
            bestdiff = totdiff;
            }
        }
    PalMapTable[i] = bestcol;
    }

// Perform color reduction

BYTE *ptr = (BYTE *)Bmp.bmptr;
bmpos = 0;
for (int y=0; y<InfoHeader.biHeight; y++)
    {
    for (int x=0; x<InfoHeader.biWidth; x++)
        {
        ptr[bmpos+x] = ptr[bmpos+x] & 3; //PalMapTable[ptr[bmpos+x]];
        }
    bmpos += InfoHeader.biWidth;
    }

// Draw it -------------------------------------------------------------------

HDC WinHDC = GetDC(Form1->Handle);
StretchDIBits(WinHDC,
                0,
                0,
                InfoHeader.biWidth,
                InfoHeader.biHeight,
                0,
                0,
                InfoHeader.biWidth,
                InfoHeader.biHeight,
                Bmp.bmptr,
                (BITMAPINFO *) &Bmp.bminfo,
                DIB_RGB_COLORS,
                SRCCOPY);
ReleaseDC(Form1->Handle, WinHDC);

// Convert to NES tile format ------------------------------------------------

BYTE CHR[0x4000];
BYTE *tileline;
bmpos = 0;
int chrpos = 0, ntpos = 0;
int tilesy = InfoHeader.biHeight >> 3;
int tilesx = InfoHeader.biWidth >> 3;
int numtiles;
bool IsDupe;
BYTE DupeTile;

memset(CHR, 0, 0x4000);
for (int y=0; y<tilesy; y++)
    {
    for (int x=0; x<tilesx; x++)
        {
        for (int i=0; i<8; i++)
            {
            tileline = &ptr[(((y << 3) + i) * InfoHeader.biWidth) + (x << 3)];
            CHR[chrpos+i] = GetBP(tileline, 0);
            CHR[chrpos+i+8] = GetBP(tileline, 1);
            }
        // Check that tile isn't a dupe
        IsDupe = false;
       numtiles = chrpos >> 4;
        for (int j=0; j<numtiles; j++)
            {
            if (memcmp(&CHR[j << 4], &CHR[chrpos], 16) == 0)
                {   // Duplicate tile, don't store it
                IsDupe = true;
                DupeTile = (BYTE)j;
                break;
                }
            }
        if (IsDupe)
            NameTable[ntpos++] = DupeTile;
        else
            {
            if (numtiles >= 256)
                throw Exception("More than 256 distinct tiles in a single name table.");
            chrpos += 16;
            NameTable[ntpos++] = (BYTE)numtiles;
            }
        }
    }
while (chrpos & 0x800)  // Pad to 2K
    chrpos++;

// Create filenames

strcpy(ChrFileName, FileName);
strtok(ChrFileName, ".");
strcat(ChrFileName, ".CHR");
strcpy(PalFileName, FileName);
strtok(PalFileName, ".");
strcat(PalFileName, ".PAL");
strcpy(NameFileName, FileName);
strtok(NameFileName, ".");
strcat(NameFileName, ".NAM");
strcpy(PPUFileName, FileName);
strtok(PPUFileName, ".");
strcat(PPUFileName, ".PPU");

// Save CHR ------------------------------------------------------------------

FileDump(ChrFileName, CHR, chrpos);
FileDump(NameFileName, NameTable, tilesx*tilesy);

///////////////////

//int PPUAddr = 0x2000;
}
//---------------------------------------------------------------------------
void __fastcall TForm1::FormClose(TObject *Sender, TCloseAction &Action)
{
if (BmpLoaded)
    {
    GlobalFree(FilePtr);
    DeleteObject(Bmp.bmhnd);
    }
}

// Decompress bitmap ---------------------------------------------------------

void TForm1::DecompressBitmap(void)
{
BYTE n, c;
int ofs = FileHeader.bfOffBits;
int bmpos = (InfoHeader.biWidth * InfoHeader.biHeight) - InfoHeader.biWidth;
BYTE *ptr = (BYTE *)Bmp.bmptr;
if (InfoHeader.biCompression == BI_RGB)
    {   // Uncompressed
    if (FileSize - ofs < InfoHeader.biWidth * InfoHeader.biHeight)
        throw Exception("Incomplete bitmap data.");
    for (int y=0; y<InfoHeader.biHeight; y++)
        {
        for (int x=0; x<InfoHeader.biWidth; x++)
            {
            ptr[bmpos+x] = FilePtr[ofs++];
            }
        bmpos -= InfoHeader.biWidth;
        }
    return;
    }

// RLE compression. Short rows and deltas can leave pixels untouched.
memset(ptr, 0, InfoHeader.biWidth * InfoHeader.biHeight);
int rowstart = bmpos;
while(1)
    {
    if (FileSize - ofs < 2)
        throw Exception("Incomplete RLE command.");
    n = FilePtr[ofs++];
    c = FilePtr[ofs++];
    int count = n ? n : (c > 2 ? c : 0);
    if (count && (rowstart < 0 || bmpos + count > rowstart + InfoHeader.biWidth))
        throw Exception("RLE run extends beyond the row.");
    if (n == 0)
        {
        if (c == 0)
            {   // end of line
            rowstart -= InfoHeader.biWidth;
            if (rowstart < -InfoHeader.biWidth)
                throw Exception("Too many RLE rows.");
            bmpos = rowstart;
            }
        else if (c == 1)
            {   // end of bitmap
            break;
            }
        else if (c == 2)
            {   // delta
            if (FileSize - ofs < 2)
                throw Exception("Incomplete RLE delta.");
            int x = bmpos - rowstart + FilePtr[ofs++];
            rowstart -= FilePtr[ofs++] * InfoHeader.biWidth;
            if (rowstart < 0 || x > InfoHeader.biWidth)
                throw Exception("RLE delta extends beyond the bitmap.");
            bmpos = rowstart + x;
            }
        else
            {
            if (FileSize - ofs < c + (c & 1))
                throw Exception("Incomplete RLE literal.");
            for (int i=0; i<c; i++)
                ptr[bmpos++] = FilePtr[ofs++];
            if (c & 1)
                ofs++;
            }
        }
    else
        {   // n pixels of color c
        for (int i=0; i<n; i++)
            ptr[bmpos++] = c;
        }
    }
}

//---------------------------------------------------------------------------

BYTE TForm1::GetBP(BYTE *data, int bp)
{
return BYTE((((data[0] >> bp) & 1) << 7) |
            (((data[1] >> bp) & 1) << 6) |
            (((data[2] >> bp) & 1) << 5) |
            (((data[3] >> bp) & 1) << 4) |
            (((data[4] >> bp) & 1) << 3) |
            (((data[5] >> bp) & 1) << 2) |
            (((data[6] >> bp) & 1) << 1) |
            (((data[7] >> bp) & 1)));
}

//---------------------------------------------------------------------------

void TForm1::FileDump(char *file, void *data, int size)
{
unsigned long NumBytes;
FileHandle = CreateFile(file,
                        GENERIC_WRITE,
                        NULL,
                        NULL,
                        CREATE_ALWAYS,
                        FILE_ATTRIBUTE_NORMAL,
                        NULL);
WriteFile(FileHandle,
        data,
        size,
        &NumBytes,
        NULL);
CloseHandle(FileHandle);
}
