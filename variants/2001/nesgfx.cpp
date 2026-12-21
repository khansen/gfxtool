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
if (BmpLoaded)
    GlobalFree(FilePtr);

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

FilePtr = (BYTE *)GlobalAlloc(GMEM_FIXED, FileSize);
if (FilePtr == NULL)
    {
    Application->MessageBox("Fatal error: Could not allocate memory for file.", "Error message", MB_OK);
    Application->Terminate();
    }

// Read contents of file

unsigned long NumBytes;
ReadFile(FileHandle,
        FilePtr,
        FileSize,
        &NumBytes,
        NULL);
CloseHandle(FileHandle);

memcpy((void *)&FileHeader, FilePtr, 14);
memcpy((void *)&InfoHeader, &FilePtr[14], 40);

if (InfoHeader.biBitCount != 8)
    {
    Application->MessageBox("Sorry, only 8-bit bitmaps allowed.", "Error message", MB_OK);
    Application->Terminate();
    }

if (BmpLoaded)
    DeleteObject(Bmp.bmhnd);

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

Bmp.bmhnd = CreateDIBSection(GetDC(Form1->Handle),
                                (BITMAPINFO *)&Bmp.bminfo,
                                DIB_RGB_COLORS,
                                &Bmp.bmptr,
                                NULL,
                                NULL);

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
int chrpos = 16, ntpos = 0;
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

BmpLoaded = true;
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
int ofs = 14 + 40 + 4*256;  // start of pixel data
int bmpos = (InfoHeader.biWidth * InfoHeader.biHeight) - InfoHeader.biWidth;
BYTE *ptr = (BYTE *)Bmp.bmptr;
if (InfoHeader.biCompression == BI_RGB)
    {   // Uncompressed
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

// RLE compression
while(1)
    {
    n = FilePtr[ofs++];
    c = FilePtr[ofs++];
    if (n == 0)
        {
        if (c == 0)
            {   // end of line
            bmpos -= InfoHeader.biWidth * 2;
            while (ofs & 1)
                ofs++;
            }
        else if (c == 1)
            {   // end of bitmap
            break;
            }
        else if (c == 2)
            {   // delta
            bmpos += FilePtr[ofs++];
            bmpos -= FilePtr[ofs++] * InfoHeader.biWidth;
            }
        else
            {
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
