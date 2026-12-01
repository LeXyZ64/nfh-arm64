#ifndef INTRAFONT_H
#define INTRAFONT_H

/*
 * intraFont compatibility layer (SDL2 + FreeType).
 *
 * The PSP version rendered TTF glyphs into a GU texture. This version rasterizes
 * the same glyph set with FreeType into an SDL texture atlas, and reproduces the
 * original layout rules, so the ~300 text calls in the game are unchanged.
 *
 * Only the subset the game uses is implemented:
 *   intraFontInit / intraFontLoadTTF / intraFontActivate / intraFontSetStyle /
 *   intraFontPrint / intraFontMeasureText / intraFontTextHeight
 * Shadow and rotation (never used by the game) are accepted and ignored.
 * Strings are always UTF-8.
 */

#include <stdbool.h>

#define INTRAFONT_ALIGN_LEFT    0x00000000
#define INTRAFONT_ALIGN_CENTER  0x00000200
#define INTRAFONT_ALIGN_RIGHT   0x00000400
#define PGF_ALIGN_MASK          0x00000600

/* Accepted for source compatibility; text is always interpreted as UTF-8. */
#define INTRAFONT_STRING_UTF8   0x00010000

typedef struct intraFont intraFont;

int  intraFontInit(void);
void intraFontShutdown(void);

/* `size` is the pixel size (72 dpi), fractional sizes such as 17.9 are honoured. */
intraFont* intraFontLoadTTF(const char* filename, unsigned int options, float size);
void       intraFontUnload(intraFont* font);

/* linear == true: bilinear filtering when glyphs are drawn scaled. */
void intraFontActivate(intraFont* font, bool linear);

/* size = scale factor applied to the loaded size; color = 0xAABBGGRR. */
void intraFontSetStyle(intraFont* font, float size, unsigned int color,
                       unsigned int shadowColor, float angle, unsigned int options);

/* (x, y) = left/center/right edge and BASELINE of the first line. Returns end x. */
float intraFontPrint(intraFont* font, float x, float y, const char* text);
float intraFontMeasureText(intraFont* font, const char* text);
int   intraFontTextHeight(intraFont* font);

#endif /* INTRAFONT_H */
