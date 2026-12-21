//---------------------------------------------------------------------------
#ifndef colrepH
#define colrepH
//---------------------------------------------------------------------------
#include <Classes.hpp>
#include <Controls.hpp>
#include <StdCtrls.hpp>
#include <Forms.hpp>
#include <Dialogs.hpp>
#include <Menus.hpp>
#include <Mask.hpp>
//---------------------------------------------------------------------------
class TForm1 : public TForm
{
__published:	// IDE-managed Components
    TMainMenu *MainMenu1;
    TOpenDialog *OpenDialog1;
    TMenuItem *File1;
    TMenuItem *Open1;
    TMenuItem *Exit1;
    TMenuItem *Convert1;
    void __fastcall Exit1Click(TObject *Sender);
    void __fastcall Open1Click(TObject *Sender);
    void __fastcall FormClose(TObject *Sender, TCloseAction &Action);
private:	// User declarations
public:		// User declarations
    bool    BmpLoaded;
    void DecompressBitmap(void);
    void FileDump(char *file, void *data, int size);
    Bitmap256   Bmp;
    BITMAPFILEHEADER    FileHeader;
    BITMAPINFOHEADER    InfoHeader;
    char    FileName[256];
    char    ChrFileName[256];
    char    PalFileName[256];
    char    NameFileName[256];
    char    PPUFileName[256];
    void    *FileHandle;
    int     FileSize;
    BYTE    *FilePtr;
    BYTE    PalMapTable[256];
    BYTE    NameTable[64*64];
    BYTE    GetBP(BYTE *data, int bp);
    __fastcall TForm1(TComponent* Owner);
};
//---------------------------------------------------------------------------
extern PACKAGE TForm1 *Form1;
//---------------------------------------------------------------------------
#endif
