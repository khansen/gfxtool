typedef struct {
    BITMAPINFOHEADER bmiHeader;
    RGBQUAD          bmiColors[256];
    } BITMAPINFO256;

typedef struct {
void *bmptr;
void *bmhnd;
BITMAPINFO256 bminfo;
} Bitmap256;
