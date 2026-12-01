#include "intraFont.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#include "../graphics/g2d.h"

/* Same character set the PSP version cached. {first, count} pairs. The glyph
 * index of a character is its position in the concatenation of the ranges
 * (first matching range wins), exactly like the original intraFontGetID(). */
static const unsigned short RANGES[][2] = {
    {32, 126},      /* ASCII (+ C1 controls, never present in the font) */
    {0xA0, 96},     /* Latin-1 supplement */
    {0x400, 256},   /* Cyrillic */
    {0x2010, 50},   /* General punctuation */
    {0x20AC, 1},    /* Euro */
    {0x2116, 1},    /* Numero sign */
    {0x2122, 1},    /* Trade mark */
    {0x490, 2},
    {0x406, 2},
    {0x407, 2},
    {0x404, 2}
};
#define N_RANGES ((int)(sizeof(RANGES) / sizeof(RANGES[0])))

typedef struct {
    short x, y;         /* position in atlas */
    short w, h;         /* bitmap size */
    short left, top;    /* bearing */
    short advance;      /* in quarter pixels (as in the original) */
    bool  valid;        /* drawable bitmap present in atlas */
} Glyph;

struct intraFont {
    int       n_glyphs;
    Glyph*    glyph;
    int       advancey;         /* (ascender - descender) in whole pixels */

    int             atlas_size;
    unsigned char*  pixels;     /* RGBA, white + coverage in alpha */
    SDL_Texture*    tex[2];     /* [0] nearest, [1] linear (created lazily) */

    float        size;          /* style scale */
    unsigned int color;
    unsigned int options;
    bool         linear;
};

static FT_Library g_ft = NULL;

int intraFontInit(void) {
    if (g_ft)
        return 1;
    return FT_Init_FreeType(&g_ft) == 0;
}

void intraFontShutdown(void) {
    if (g_ft) {
        FT_Done_FreeType(g_ft);
        g_ft = NULL;
    }
}

/* Same as original intraFontGetID(): returns glyph index or -1. */
static int glyph_index(const intraFont* f, unsigned int cp) {
    int id = 0;
    for (int j = 0; j < N_RANGES; j++) {
        if (cp >= RANGES[j][0] && cp < (unsigned)(RANGES[j][0] + RANGES[j][1])) {
            id += (int)(cp - RANGES[j][0]);
            return id < f->n_glyphs ? id : -1;
        }
        id += RANGES[j][1];
    }
    return -1;
}

/* Minimal UTF-8 decoder. Invalid bytes yield U+FFFD (not in the glyph set). */
static unsigned int utf8_next(const unsigned char** pp) {
    const unsigned char* p = *pp;
    unsigned int c = *p++;
    int extra = 0;
    if (c < 0x80)              { *pp = p; return c; }
    else if ((c & 0xE0) == 0xC0) { c &= 0x1F; extra = 1; }
    else if ((c & 0xF0) == 0xE0) { c &= 0x0F; extra = 2; }
    else if ((c & 0xF8) == 0xF0) { c &= 0x07; extra = 3; }
    else                       { *pp = p; return 0xFFFD; }
    while (extra--) {
        if ((*p & 0xC0) != 0x80) { *pp = p; return 0xFFFD; }
        c = (c << 6) | (*p++ & 0x3F);
    }
    *pp = p;
    return c;
}

/* ------------------------------------------------------------------------- */

static bool build_atlas(intraFont* font, FT_Face face) {
    int total = 0;
    for (int r = 0; r < N_RANGES; r++)
        total += RANGES[r][1];
    font->n_glyphs = total;
    font->glyph = (Glyph*)calloc(total, sizeof(Glyph));
    if (!font->glyph)
        return false;

    /* Try 512, then 1024, 2048 until every glyph fits. */
    for (int size = 512; size <= 2048; size *= 2) {
        free(font->pixels);
        font->pixels = (unsigned char*)calloc((size_t)size * size, 4);
        if (!font->pixels)
            return false;
        font->atlas_size = size;

        int tx = 1, ty = 1, row_h = 0, mapped = 0;
        bool overflow = false;
        memset(font->glyph, 0, total * sizeof(Glyph));

        for (int r = 0; r < N_RANGES && !overflow; r++) {
            for (int i = 0; i < RANGES[r][1]; i++, mapped++) {
                unsigned int cp = RANGES[r][0] + i;
                Glyph* g = &font->glyph[mapped];

                if (FT_Get_Char_Index(face, cp) == 0)
                    continue;       /* not in this font: no advance, nothing drawn */
                if (FT_Load_Char(face, cp, FT_LOAD_RENDER | FT_LOAD_NO_BITMAP | FT_LOAD_TARGET_NORMAL))
                    continue;

                FT_GlyphSlot slot = face->glyph;
                unsigned bw = slot->bitmap.width, bh = slot->bitmap.rows;

                /* Quirk kept from the original: empty glyphs other than ' ' stay
                 * completely zero (including advance). */
                if (cp != 32 && (bw == 0 || bh == 0))
                    continue;

                g->w = (short)bw;
                g->h = (short)bh;
                g->top = (short)slot->bitmap_top;
                g->left = (short)slot->bitmap_left;
                g->advance = (short)((short)slot->advance.x >> 4);

                if (bw == 0 || bh == 0)
                    continue;       /* space: advance only */

                if (tx + (int)bw + 2 > size) {
                    ty += row_h + 1;
                    tx = 1;
                    row_h = 0;
                }
                if (ty + (int)bh + 2 > size) {
                    overflow = true;
                    break;
                }
                g->x = (short)tx;
                g->y = (short)ty;
                g->valid = true;

                for (unsigned yy = 0; yy < bh; yy++) {
                    for (unsigned xx = 0; xx < bw; xx++) {
                        unsigned char cov = slot->bitmap.buffer[yy * slot->bitmap.pitch + xx];
                        unsigned char* px = font->pixels + ((size_t)(ty + yy) * size + (tx + xx)) * 4;
                        px[0] = px[1] = px[2] = 255;
                        px[3] = cov;
                    }
                }
                tx += (int)bw + 1;
                if ((int)bh > row_h)
                    row_h = (int)bh;
            }
        }
        if (!overflow)
            return true;
    }
    return false;
}

intraFont* intraFontLoadTTF(const char* filename, unsigned int options, float size) {
    if (size <= 0.0f || size > 30.0f || !filename)
        return NULL;
    if (!g_ft && !intraFontInit())
        return NULL;

    FT_Face face;
    if (FT_New_Face(g_ft, filename, 0, &face)) {
        fprintf(stderr, "intraFont: cannot open font '%s'\n", filename);
        return NULL;
    }
    /* 72 dpi => size is in pixels, and fractional sizes work. */
    if (FT_Set_Char_Size(face, 0, (FT_F26Dot6)(size * 64), 72, 72)) {
        FT_Done_Face(face);
        return NULL;
    }

    intraFont* font = (intraFont*)calloc(1, sizeof(intraFont));
    if (!font) {
        FT_Done_Face(face);
        return NULL;
    }
    font->size = 1.0f;
    font->color = 0xFFFFFFFF;
    font->options = options;
    font->advancey = (int)(face->size->metrics.ascender - face->size->metrics.descender) >> 6;

    bool ok = build_atlas(font, face);
    FT_Done_Face(face);
    if (!ok) {
        intraFontUnload(font);
        return NULL;
    }
    return font;
}

void intraFontUnload(intraFont* font) {
    if (!font)
        return;
    for (int i = 0; i < 2; i++)
        if (font->tex[i])
            SDL_DestroyTexture(font->tex[i]);
    free(font->pixels);
    free(font->glyph);
    free(font);
}

void intraFontActivate(intraFont* font, bool linear) {
    if (font)
        font->linear = linear;
}

void intraFontSetStyle(intraFont* font, float size, unsigned int color,
                       unsigned int shadowColor, float angle, unsigned int options) {
    (void)shadowColor;
    (void)angle;
    if (!font)
        return;
    font->size = size;
    font->color = color;
    font->options = (options & PGF_ALIGN_MASK) | (font->options & ~PGF_ALIGN_MASK);
}

/* ------------------------------------------------------------------------- */

/* Width of the text up to the first newline. */
static float measure_line(const intraFont* font, const unsigned char* p) {
    float x = 0.0f;
    while (*p && *p != '\n') {
        int id = glyph_index(font, utf8_next(&p));
        if (id >= 0)
            x += font->glyph[id].advance * font->size * 0.25f;
    }
    return x;
}

float intraFontMeasureText(intraFont* font, const char* text) {
    if (!font || !text)
        return 0.0f;
    return measure_line(font, (const unsigned char*)text);
}

/* Height of '!' (glyph #1 in the set) scaled - used by the game to turn a
 * "top" coordinate into the baseline coordinate Print() expects. */
int intraFontTextHeight(intraFont* font) {
    if (!font || font->n_glyphs < 2)
        return 0;
    return (int)ceilf(font->glyph[1].h * font->size);
}

static SDL_Texture* atlas_texture(intraFont* font) {
    int slot = font->linear ? 1 : 0;
    if (font->tex[slot])
        return font->tex[slot];

    SDL_Renderer* ren = (SDL_Renderer*)g2dGetRenderer();
    if (!ren)
        return NULL;
    /* The scale filter is fixed at creation time on every SDL2 version, hence
     * one atlas texture per filter, created on demand. */
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, slot ? "1" : "0");
    SDL_Texture* t = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC,
                                       font->atlas_size, font->atlas_size);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    if (!t)
        return NULL;
    SDL_UpdateTexture(t, NULL, font->pixels, font->atlas_size * 4);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    font->tex[slot] = t;
    return t;
}

float intraFontPrint(intraFont* font, float x, float y, const char* text) {
    if (!font || !text || !*text)
        return x;
    SDL_Renderer* ren = (SDL_Renderer*)g2dGetRenderer();
    SDL_Texture* atlas = atlas_texture(font);
    if (!ren || !atlas)
        return x;

    SDL_SetTextureColorMod(atlas, G2D_GET_R(font->color), G2D_GET_G(font->color), G2D_GET_B(font->color));
    SDL_SetTextureAlphaMod(atlas, G2D_GET_A(font->color));

    const unsigned int align = font->options & PGF_ALIGN_MASK;
    const float scale = font->size;
    /* Original layout: baseline of line 1 is exactly y; every '\n' advances by
     * advancey * scale / 4 (a quarter of the real line height - which is why the
     * game's error screen uses "\n\n\n"). Reproduced on purpose. */
    const float line_step = font->advancey * scale * 0.25f;
    float height = line_step;               /* i==0 adds one step below -> 2*step */
    float top = y - 2.0f * height;
    float left = x, width = 0.0f;

    const unsigned char* p = (const unsigned char*)text;
    bool first = true;
    while (*p) {
        const unsigned char* here = p;
        unsigned int cp = utf8_next(&p);

        if (first || cp == '\n') {
            const unsigned char* rest = (cp == '\n') ? p : here;
            left = x;
            if (align == INTRAFONT_ALIGN_RIGHT)
                left -= measure_line(font, rest);
            else if (align == INTRAFONT_ALIGN_CENTER)
                left -= measure_line(font, rest) / 2.0f;
            width = 0.0f;
            height += line_step;
            first = false;
        }

        int id = glyph_index(font, cp);
        if (id < 0)
            continue;
        const Glyph* g = &font->glyph[id];

        if (g->valid) {
            /* The GU truncated sprite corners to whole pixels; do the same so
             * glyph shapes stay stable at fractional scales/positions. */
            float xl = left + width + g->left * scale;
            float yu = top + height - g->top * scale;
            int x0 = (int)floorf(xl), y0 = (int)floorf(yu);
            int x1 = (int)floorf(xl + g->w * scale), y1 = (int)floorf(yu + g->h * scale);
            if (x1 <= x0) x1 = x0 + 1;
            if (y1 <= y0) y1 = y0 + 1;
            SDL_Rect src = { g->x, g->y, g->w, g->h };
            SDL_Rect dst = { x0, y0, x1 - x0, y1 - y0 };
            SDL_RenderCopy(ren, atlas, &src, &dst);
        }
        width += g->advance * scale * 0.25f;
    }
    return left + width;
}
