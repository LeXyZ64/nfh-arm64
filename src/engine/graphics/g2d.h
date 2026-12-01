#ifndef G2D_H
#define G2D_H

/*
 * g2d - thin 2D drawing layer.
 *
 * Originally a wrapper around glib2d / PSP GU. This version draws through an
 * SDL2 renderer. The public API (function names, argument order, color format,
 * coordinate conventions) is intentionally identical to the PSP version so
 * that game code does not need to change.
 *
 * All coordinates are in the game's native 480x272 space. Scaling that canvas
 * to the real display is done in g2d_Flip() (see g2d.c).
 *
 * This header must stay free of SDL includes so game code does not depend on it.
 */

#include <stdbool.h>
#include <stdio.h>      /* The PSP headers used to drag these in transitively; many game */
#include <stdlib.h>     /* files call fopen/sprintf/memset/strcpy relying on that.      */
#include <string.h>

/* ---- native canvas -------------------------------------------------------- */
#define G2D_SCR_W (480)
#define G2D_SCR_H (272)
#define G2D_VOID 0

/* ---- colors ---------------------------------------------------------------
 * Packed as 0xAABBGGRR (i.e. r | g<<8 | b<<16 | a<<24), same as glib2d.
 * Input range of every component is 0..255.
 */
#define G2D_RGBA(r,g,b,a) (((unsigned int)(r)) | (((unsigned int)(g)) << 8) | \
                           (((unsigned int)(b)) << 16) | (((unsigned int)(a)) << 24))
#define G2D_RGB(r,g,b)    G2D_RGBA(r, g, b, 255)

#define G2D_GET_R(color) (((color)      ) & 0xFF)
#define G2D_GET_G(color) (((color) >>  8) & 0xFF)
#define G2D_GET_B(color) (((color) >> 16) & 0xFF)
#define G2D_GET_A(color) (((color) >> 24) & 0xFF)

typedef int          g2dAlpha;
typedef unsigned int g2dColor;

/* Kept as an enum (not #defines) on purpose: some game files define their own
 * GRAY macro after including this header, exactly as they did with glib2d. */
enum g2dColors {
    /* Primary colors */
    RED = 0xFF0000FF,
    GREEN = 0xFF00FF00,
    BLUE = 0xFFFF0000,
    /* Secondary colors */
    CYAN = 0xFFFFFF00,
    MAGENTA = 0xFFFF00FF,
    YELLOW = 0xFF00FFFF,
    /* Tertiary colors */
    AZURE = 0xFFFF7F00,
    VIOLET = 0xFFFF007F,
    ROSE = 0xFF7F00FF,
    ORANGE = 0xFF007FFF,
    CHARTREUSE = 0xFF00FF7F,
    SPRING_GREEN = 0xFF7FFF00,
    /* Grayscale */
    WHITE = 0xFFFFFFFF,
    LITEGRAY = 0xFFBFBFBF,
    GRAY = 0xFF7F7F7F,
    DARKGRAY = 0xFF3F3F3F,
    BLACK = 0xFF000000
};

/* ---- enums ---------------------------------------------------------------- */
typedef enum {
    G2D_UP_LEFT,
    G2D_UP_RIGHT,
    G2D_DOWN_RIGHT,
    G2D_DOWN_LEFT,
    G2D_CENTER
} g2dCoord_Mode;

typedef enum {
    G2D_VSYNC = 1   /* pace the frame to 60 FPS */
} g2dFlip_Mode;

/* PSP texture storage formats. The SDL backend always keeps textures as
 * 32-bit RGBA, so the value is accepted for source compatibility and ignored.
 * (Side effect: no more palette-quantization artifacts, e.g. the "ash" on the
 * floor that forced G2D_RGBA8888 for houseBg2.) */
typedef enum {
    G2D_RGBA8888 = 0,
    G2D_CLUT8    = 1,
    G2D_CLUT4    = 2
} g2dTexFormat;

/* ---- image ----------------------------------------------------------------- */
struct SDL_Texture;     /* opaque: keeps SDL out of game code */
struct SDL_Renderer;

typedef struct {
    int w, h;                   /* real width/height in pixels */
    struct SDL_Texture* tex;    /* backend texture */
} g2dImage;

/* ---- lifecycle -------------------------------------------------------------- */
/* Create window + renderer + 480x272 canvas. Returns true on success. */
bool g2dInit(void);
void g2dTerm(void);

/* ---- images ----------------------------------------------------------------- */
/* Returns NULL if the file is missing/unreadable (same as the PSP version). */
g2dImage* g2d_LoadImage(const char* filename, g2dTexFormat pallete);
void g2d_FreeImage(g2dImage* image);

/* ---- drawing ---------------------------------------------------------------- */
void g2d_Clear(g2dColor color);
void g2d_DrawImageExt(g2dImage* tex, int x, int y, int w, int h, g2dColor color,
                      int srcx, int srcy, int srcw, int srch, int r, int a, g2dCoord_Mode mode);
void g2d_DrawImage(g2dImage* tex, int x, int y, g2dColor color, int r, int a, g2dCoord_Mode mode);
void g2d_DrawRectFilled(int x, int y, int w, int h, g2dColor color, int a);

/* Present the frame (scaled to the window) and pace to 60 FPS. */
void g2d_Flip(g2dFlip_Mode mode);

/* PSP GU needed explicit batch flushing before text; SDL does not. Kept as a
 * no-op because game/font code still calls it. */
void g2d_FlushBatch(void);

/* ---- backend access for engine/fonts ---------------------------------------- */
struct SDL_Renderer* g2dGetRenderer(void);

#endif /* G2D_H */
