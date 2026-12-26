/*
 * Grade label for the meter, drawn in the game's own Baveuse font with its
 * outline variant underneath, the way the game draws titles such as
 * "HOW TO THROW". Font and strings are read from the player's disc files at
 * load time (docs/fonts.md); nothing from the game is embedded.
 */
#include "label.h"

#include "bbfont.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The game's grade strings; English fallbacks if pqrs.loc is missing. */
static const char* const kKeys[4] = {"TUTORIAL_LIGHT_THROW", "TUTORIAL_MEDIUM_THROW",
                                     "TUTORIAL_HEAVY_THROW", "TUTORIAL_PERFECT_THROW"};
static const char* const kFallback[4] = {"Light Throw!", "Medium Throw!", "Strong Throw!",
                                         "Power Throw!!"};

/* Baveuse48 is the largest size, so it stays sharp when scaled to HD. The
 * outline mask sits at (-3, -6) relative to the plain glyphs at this size. */
#define FONT_FILL "Baveuse48.gfn"
#define FONT_OUTLINE "Baveuse48Outline.gfn"
#define FONT_PX 48.0f
#define OUTLINE_DX -3.0f
#define OUTLINE_DY -6.0f

static bbfont_font g_fill, g_outline;
static uint32_t g_tex_fill, g_tex_outline;
static char g_text[4][96];
static int g_ready;

static int try_open(char* out, size_t size, const char* dir, const char* file)
{
    snprintf(out, size, "%s/files/sku_us/%s", dir, file);
    FILE* f = fopen(out, "rb");
    if (!f)
        return 0;
    fclose(f);
    return 1;
}

/* BOOMBLOX_GAME_DIR (set by tools/run.sh) or the layouts the runner uses. */
static int find_file(char* out, size_t size, const char* file)
{
    const char* env = getenv("BOOMBLOX_GAME_DIR");
    if (env && try_open(out, size, env, file))
        return 1;
    static const char* const dirs[] = {"extracted/BoomBlox", "orig/extracted", "."};
    for (size_t i = 0; i < sizeof dirs / sizeof dirs[0]; i++)
        if (try_open(out, size, dirs[i], file))
            return 1;
    return 0;
}

int label_init(const ModernGekkoOverlayApi* overlay)
{
    char path[1024];
    for (int i = 0; i < 4; i++)
        snprintf(g_text[i], sizeof g_text[i], "%s", kFallback[i]);

    if (find_file(path, sizeof path, "pqrs.loc")) {
        bbfont_loc loc;
        if (bbfont_loc_load_file(&loc, path) == BBFONT_OK) {
            const char* lang = getenv("BOOMBLOX_LANG");
            if (!lang || bbfont_loc_language_index(lang) < 1)
                lang = "en-us";
            for (int i = 0; i < 4; i++) {
                char text[96];
                if (bbfont_loc_get(&loc, kKeys[i], lang, text, sizeof text) == BBFONT_OK)
                    snprintf(g_text[i], sizeof g_text[i], "%s", text);
            }
            bbfont_loc_free(&loc);
        }
    }

    if (!find_file(path, sizeof path, "Font.rpk")) {
        fprintf(stderr, "[pullback] Font.rpk not found; meter has no label\n");
        return 0;
    }
    bbfont_rpk rpk;
    bbfont_status status = bbfont_rpk_load_file(&rpk, path);
    if (status != BBFONT_OK) {
        fprintf(stderr, "[pullback] %s: %s\n", path, bbfont_strerror(status));
        return 0;
    }
    const bbfont_asset* fill = bbfont_rpk_find(&rpk, FONT_FILL);
    const bbfont_asset* outline = bbfont_rpk_find(&rpk, FONT_OUTLINE);
    int ok = fill && outline && bbfont_gfn_parse(&g_fill, fill->data, fill->size) == BBFONT_OK &&
             bbfont_gfn_parse(&g_outline, outline->data, outline->size) == BBFONT_OK;
    bbfont_rpk_free(&rpk);
    if (!ok) {
        fprintf(stderr, "[pullback] could not read %s / %s\n", FONT_FILL, FONT_OUTLINE);
        bbfont_font_free(&g_fill);
        bbfont_font_free(&g_outline);
        return 0;
    }
    g_tex_fill = overlay->create_texture(g_fill.rgba, (uint32_t)g_fill.atlas_w,
                                         (uint32_t)g_fill.atlas_h);
    g_tex_outline = overlay->create_texture(g_outline.rgba, (uint32_t)g_outline.atlas_w,
                                            (uint32_t)g_outline.atlas_h);
    g_ready = g_tex_fill && g_tex_outline;
    return g_ready;
}

void label_shutdown(void)
{
    g_ready = 0;
    bbfont_font_free(&g_fill);
    bbfont_font_free(&g_outline);
}

/* Width of the text in font pixels, skipping the game's backslash escapes. */
static float text_width(const char* text)
{
    float width = 0;
    uint32_t cp;
    int n;
    for (const char* p = text; (n = bbfont_utf8_next(p, &cp)) > 0; p += n) {
        if (cp == '\\')
            break;
        const bbfont_glyph* g = bbfont_find_glyph(&g_fill, cp);
        if (g)
            width += (float)g->advance;
    }
    return width;
}

static void draw_run(const ModernGekkoOverlayApi* o, const bbfont_font* font, uint32_t texture,
                     const char* text, float x, float y, float scale, float dx, float dy,
                     uint32_t color)
{
    const float iw = 1.0f / (float)font->atlas_w, ih = 1.0f / (float)font->atlas_h;
    float pen = x;
    uint32_t cp;
    int n;
    for (const char* p = text; (n = bbfont_utf8_next(p, &cp)) > 0; p += n) {
        if (cp == '\\')
            break;
        /* Advances come from the plain font so both layers line up. */
        const bbfont_glyph* advance = bbfont_find_glyph(&g_fill, cp);
        const bbfont_glyph* g = bbfont_find_glyph(font, cp);
        if (g && g->w > 0 && g->h > 0) {
            float gx = pen + ((float)g->x_offset + dx) * scale;
            float gy = y + ((float)g->y_offset + dy) * scale;
            o->image(texture, gx, gy, gx + (float)g->w * scale, gy + (float)g->h * scale,
                     (float)g->x * iw, (float)g->y * ih, (float)(g->x + g->w) * iw,
                     (float)(g->y + g->h) * ih, color);
        }
        if (advance)
            pen += (float)advance->advance * scale;
    }
}

void label_draw(const ModernGekkoOverlayApi* o, int grade, float right_x, float baseline_y,
                float size, uint32_t fill, double alpha, double pop)
{
    if (!g_ready || grade < 0 || grade > 3)
        return;
    const char* text = g_text[grade];
    const float scale = size / FONT_PX * (float)pop;
    const float width = text_width(text) * scale;
    const float x = right_x - width;
    const float y = baseline_y - (float)g_fill.baseline * scale;
    const uint32_t a = (uint32_t)(alpha < 0 ? 0 : alpha > 1 ? 255 : alpha * 255.0 + 0.5);

    /* Soft shadow, white outline, then the colored letters. */
    draw_run(o, &g_outline, g_tex_outline, text, x + 2.0f * scale, y + 3.0f * scale, scale,
             OUTLINE_DX, OUTLINE_DY, (uint32_t)(a * 0.35) << 24);
    draw_run(o, &g_outline, g_tex_outline, text, x, y, scale, OUTLINE_DX, OUTLINE_DY,
             0x00FFFFFFu | a << 24);
    draw_run(o, &g_fill, g_tex_fill, text, x, y, scale, 0, 0, fill);
}
