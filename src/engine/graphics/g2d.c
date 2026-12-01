#include "g2d.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL.h>
#include <SDL_image.h>

/* ------------------------------------------------------------------------- *
 * State
 * ------------------------------------------------------------------------- */

#define WINDOW_TITLE   "Neighbours from Hell"
#define TARGET_FPS     60

static SDL_Window*   g_window   = NULL;
static SDL_Renderer* g_renderer = NULL;
static SDL_Texture*  g_canvas   = NULL;   /* 480x272 render target everything is drawn to */
static SDL_Texture*  g_upscale  = NULL;   /* intermediate integer-scaled target ("sharp" mode) */
static int           g_upscale_k = 0;

/* How the 480x272 canvas is scaled to the screen. Never stretches: aspect ratio
 * is always preserved and the leftover area is black.
 *   sharp   (default) nearest-neighbour up to an integer multiple, then bilinear
 *                     down to the exact size: crisp pixels, no uneven columns.
 *   linear            plain bilinear (softer, one pass, cheapest).
 *   integer           largest whole-number scale that fits, nearest (pixel-exact,
 *                     but only 1x on a 640x480 screen).
 * Chosen with the NFH_SCALE environment variable (set by the launch script). */
typedef enum { SCALE_SHARP, SCALE_LINEAR, SCALE_INTEGER } ScaleMode;
static ScaleMode g_scale_mode = SCALE_SHARP;

/* ------------------------------------------------------------------------- *
 * Helpers
 * ------------------------------------------------------------------------- */

static inline int clamp_alpha(int a) {
    return a < 0 ? 0 : (a > 255 ? 255 : a);
}

/* Final alpha = alpha(color) * a / 255   (glib2d's G2D_MODULATE(color, 255, a)) */
static inline Uint8 final_alpha(g2dColor color, int a) {
    return (Uint8)((int)G2D_GET_A(color) * clamp_alpha(a) / 255);
}

struct SDL_Renderer* g2dGetRenderer(void) {
    return g_renderer;
}

/* ------------------------------------------------------------------------- *
 * Presenting: scale the 480x272 canvas into the window
 *
 * All scaling policy lives here (see ScaleMode above); drawing code never
 * needs to know the real screen size.
 * ------------------------------------------------------------------------- */

static SDL_Rect fit_canvas_rect(int out_w, int out_h) {
    SDL_Rect r;
    if (g_scale_mode == SCALE_INTEGER) {
        int k = out_w / G2D_SCR_W;
        int ky = out_h / G2D_SCR_H;
        if (ky < k) k = ky;
        if (k < 1) k = 1;
        r.w = G2D_SCR_W * k;
        r.h = G2D_SCR_H * k;
    } else {
        float scale = fminf((float)out_w / G2D_SCR_W, (float)out_h / G2D_SCR_H);
        r.w = (int)(G2D_SCR_W * scale + 0.5f);
        r.h = (int)(G2D_SCR_H * scale + 0.5f);
    }
    r.x = (out_w - r.w) / 2;
    r.y = (out_h - r.h) / 2;
    return r;
}

/* (Re)create the intermediate target for an integer factor k. It is sampled
 * linearly when it is shrunk to the final size, so it is created with the
 * "linear" hint; the canvas it is copied from is nearest. */
static SDL_Texture* upscale_target(int k) {
    if (g_upscale && g_upscale_k == k)
        return g_upscale;
    if (g_upscale) {
        SDL_DestroyTexture(g_upscale);
        g_upscale = NULL;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    g_upscale = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET,
                                  G2D_SCR_W * k, G2D_SCR_H * k);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    if (g_upscale) {
        SDL_SetTextureBlendMode(g_upscale, SDL_BLENDMODE_NONE);
        g_upscale_k = k;
    }
    return g_upscale;
}

static void g2d_PresentCanvas(void) {
    int out_w = 0, out_h = 0;
    SDL_GetRendererOutputSize(g_renderer, &out_w, &out_h);
    SDL_Rect dst = fit_canvas_rect(out_w, out_h);
    SDL_Texture* source = g_canvas;

    if (g_scale_mode == SCALE_SHARP && dst.w != G2D_SCR_W) {
        int k = (dst.w + G2D_SCR_W - 1) / G2D_SCR_W;     /* smallest integer >= the real scale */
        if (k < 2) k = 2;
        if (k > 4) k = 4;
        SDL_Texture* up = upscale_target(k);
        if (up) {
            SDL_SetRenderTarget(g_renderer, up);
            SDL_RenderCopy(g_renderer, g_canvas, NULL, NULL);   /* nearest, exact multiple */
            source = up;
        }
    }

    SDL_SetRenderTarget(g_renderer, NULL);
    SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 255);   /* letterbox bars are always black */
    SDL_RenderClear(g_renderer);
    SDL_RenderCopy(g_renderer, source, NULL, &dst);
    SDL_RenderPresent(g_renderer);
    SDL_SetRenderTarget(g_renderer, g_canvas);
}

/* Keep the game at 60 FPS even if vsync is unavailable or the display is faster. */
static void pace_frame(void) {
    static Uint64 next = 0;
    const Uint64 freq = SDL_GetPerformanceFrequency();
    const Uint64 step = freq / TARGET_FPS;
    Uint64 now = SDL_GetPerformanceCounter();

    if (next == 0)
        next = now;
    next += step;

    if (now < next) {
        Uint32 ms = (Uint32)(((next - now) * 1000) / freq);
        if (ms > 0)
            SDL_Delay(ms);
    } else if (now - next > step * 5) {
        next = now;     /* fell far behind (e.g. a long load): resync, don't fast-forward */
    }
}

/* ------------------------------------------------------------------------- *
 * Lifecycle
 * ------------------------------------------------------------------------- */

bool g2dInit(void) {
    if (g_renderer)
        return true;

    if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "g2d: SDL video init failed: %s\n", SDL_GetError());
        return false;
    }

    int img_flags = IMG_Init(IMG_INIT_PNG);
    if (!(img_flags & IMG_INIT_PNG))
        fprintf(stderr, "g2d: warning, PNG support not initialised: %s\n", IMG_GetError());

    /* Pixel-art: sprites must never be smoothed when the game scales them. */
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");

    Uint32 win_flags = SDL_WINDOW_SHOWN;
    int win_w = 640, win_h = 480;
    if (getenv("NFH_WINDOWED")) {           /* desktop development convenience */
        win_flags |= SDL_WINDOW_RESIZABLE;
        win_w = 960;
        win_h = 544;
    } else {
        win_flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    }

    g_window = SDL_CreateWindow(WINDOW_TITLE, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                win_w, win_h, win_flags);
    if (!g_window) {
        fprintf(stderr, "g2d: SDL_CreateWindow failed: %s\n", SDL_GetError());
        return false;
    }

    g_renderer = SDL_CreateRenderer(g_window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!g_renderer) {
        fprintf(stderr, "g2d: accelerated renderer unavailable (%s), falling back to software\n", SDL_GetError());
        g_renderer = SDL_CreateRenderer(g_window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!g_renderer) {
        fprintf(stderr, "g2d: SDL_CreateRenderer failed: %s\n", SDL_GetError());
        return false;
    }

    const char* mode = getenv("NFH_SCALE");
    if (mode && !strcmp(mode, "linear"))       g_scale_mode = SCALE_LINEAR;
    else if (mode && !strcmp(mode, "integer")) g_scale_mode = SCALE_INTEGER;
    else                                       g_scale_mode = SCALE_SHARP;

    /* The canvas is the only thing the game draws to. In "linear" mode it is the
     * texture that gets bilinearly scaled to the window; otherwise it is sampled
     * with nearest-neighbour (to the integer intermediate, or 1:1). */
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, g_scale_mode == SCALE_LINEAR ? "1" : "0");
    g_canvas = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET,
                                 G2D_SCR_W, G2D_SCR_H);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");   /* back to nearest for all sprites/fonts */
    if (!g_canvas) {
        fprintf(stderr, "g2d: cannot create %dx%d render target: %s\n", G2D_SCR_W, G2D_SCR_H, SDL_GetError());
        return false;
    }
    SDL_SetTextureBlendMode(g_canvas, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawBlendMode(g_renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderTarget(g_renderer, g_canvas);

    SDL_ShowCursor(SDL_DISABLE);
    return true;
}

void g2dTerm(void) {
    if (g_upscale)  { SDL_DestroyTexture(g_upscale);    g_upscale = NULL; }
    if (g_canvas)   { SDL_DestroyTexture(g_canvas);     g_canvas = NULL; }
    if (g_renderer) { SDL_DestroyRenderer(g_renderer);  g_renderer = NULL; }
    if (g_window)   { SDL_DestroyWindow(g_window);      g_window = NULL; }
    IMG_Quit();
}

/* ------------------------------------------------------------------------- *
 * Images
 * ------------------------------------------------------------------------- */

g2dImage* g2d_LoadImage(const char* filename, g2dTexFormat pallete) {
    (void)pallete;   /* PSP palette formats are meaningless here; always 32-bit RGBA */

    if (!g_renderer || !filename)
        return NULL;

    SDL_Surface* surf = IMG_Load(filename);
    if (!surf) {
        fprintf(stderr, "g2d: cannot load '%s': %s\n", filename, IMG_GetError());
        return NULL;
    }

    SDL_Texture* tex = SDL_CreateTextureFromSurface(g_renderer, surf);
    int w = surf->w, h = surf->h;
    SDL_FreeSurface(surf);
    if (!tex) {
        fprintf(stderr, "g2d: cannot create texture for '%s': %s\n", filename, SDL_GetError());
        return NULL;
    }
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);

    g2dImage* img = (g2dImage*)calloc(1, sizeof(g2dImage));
    if (!img) {
        SDL_DestroyTexture(tex);
        return NULL;
    }
    img->w = w;
    img->h = h;
    img->tex = tex;
    return img;
}

void g2d_FreeImage(g2dImage* image) {
    if (!image)
        return;
    if (image->tex)
        SDL_DestroyTexture(image->tex);
    free(image);
}

/* ------------------------------------------------------------------------- *
 * Drawing
 * ------------------------------------------------------------------------- */

void g2d_FlushBatch(void) {
    /* Nothing to do: SDL batches internally and has no GU-style state hazards. */
}

void g2d_Clear(g2dColor color) {
    SDL_SetRenderDrawColor(g_renderer, G2D_GET_R(color), G2D_GET_G(color), G2D_GET_B(color), 255);
    SDL_RenderClear(g_renderer);
}

/*
 * Same semantics as the glib2d-based original:
 *  - (x, y) is anchored according to `mode`.
 *  - w/h is the on-screen size (so the sprite can be scaled); a negative value
 *    mirrors the sprite.
 *  - (srcx, srcy, srcw, srch) selects the sub-rectangle of the texture.
 *  - `r` is a rotation in degrees (clockwise) around the original (x, y).
 *  - final color = color * texture, final alpha = alpha(color) * a / 255.
 *  - zero-sized draws are skipped.
 */
void g2d_DrawImageExt(g2dImage* tex, int x, int y, int w, int h, g2dColor color,
                      int srcx, int srcy, int srcw, int srch, int r, int a, g2dCoord_Mode mode) {
    if (!tex || !tex->tex || w == 0 || h == 0 || srcw <= 0 || srch <= 0)
        return;

    /* Anchor offset, computed exactly like g2dAdd() did. */
    float fx = (float)x - ((mode == G2D_UP_RIGHT || mode == G2D_DOWN_RIGHT) ? (float)w :
                           (mode == G2D_CENTER ? (float)w / 2.0f : 0.0f));
    float fy = (float)y - ((mode == G2D_DOWN_LEFT || mode == G2D_DOWN_RIGHT) ? (float)h :
                           (mode == G2D_CENTER ? (float)h / 2.0f : 0.0f));

    SDL_Rect src = { srcx, srcy, srcw, srch };
    SDL_Rect dst;
    int flip = SDL_FLIP_NONE;

    dst.x = (int)floorf(fx);
    dst.y = (int)floorf(fy);
    dst.w = w;
    dst.h = h;
    if (w < 0) { flip |= SDL_FLIP_HORIZONTAL; dst.x += w; dst.w = -w; }
    if (h < 0) { flip |= SDL_FLIP_VERTICAL;   dst.y += h; dst.h = -h; }

    SDL_SetTextureColorMod(tex->tex, G2D_GET_R(color), G2D_GET_G(color), G2D_GET_B(color));
    SDL_SetTextureAlphaMod(tex->tex, final_alpha(color, a));

    if (r == 0 && flip == SDL_FLIP_NONE) {
        SDL_RenderCopy(g_renderer, tex->tex, &src, &dst);
    } else {
        SDL_Point pivot = { x - dst.x, y - dst.y };   /* rotation pivot = the (x, y) the caller gave */
        SDL_RenderCopyEx(g_renderer, tex->tex, &src, &dst, (double)r, &pivot, (SDL_RendererFlip)flip);
    }
}

void g2d_DrawImage(g2dImage* tex, int x, int y, g2dColor color, int r, int a, g2dCoord_Mode mode) {
    if (!tex)
        return;
    g2d_DrawImageExt(tex, x, y, tex->w, tex->h, color, 0, 0, tex->w, tex->h, r, a, mode);
}

void g2d_DrawRectFilled(int x, int y, int w, int h, g2dColor color, int a) {
    if (w == 0 || h == 0)
        return;
    SDL_Rect rc = { x, y, w, h };
    if (w < 0) { rc.x += w; rc.w = -w; }
    if (h < 0) { rc.y += h; rc.h = -h; }

    SDL_SetRenderDrawColor(g_renderer, G2D_GET_R(color), G2D_GET_G(color), G2D_GET_B(color),
                           final_alpha(color, a));
    SDL_RenderFillRect(g_renderer, &rc);
}

void g2d_Flip(g2dFlip_Mode mode) {
    g2d_PresentCanvas();
    if (mode & G2D_VSYNC)
        pace_frame();
}
