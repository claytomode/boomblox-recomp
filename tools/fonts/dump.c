/*
 * dump: exercise mods/pullback-throw/bbfont.c on the user's disc files.
 *
 *   cc -std=c11 -O1 -Wall -Wextra -Imods/pullback-throw \
 *      tools/fonts/dump.c mods/pullback-throw/bbfont.c -o build/fonts/dump
 *   build/fonts/dump orig/extracted/files/sku_us build/fonts
 *
 * Writes (all game-derived, keep them under build/, never commit):
 *   <out>/<font>.png        atlas over a dark background
 *   <out>/<icon>.png        decoded .gsh icons
 *   <out>/render_*.png      text render tests (outline font under fill font)
 * and prints font metrics, fill/outline alignment and the throw strings.
 *
 * This file is part of boomblox-recomp, GPL-3.0-or-later.
 */
#include "bbfont.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- minimal PNG writer (stored deflate) ----------------------------- */

static uint32_t crc_table[256];
static void crc_init(void)
{
    for (uint32_t n = 0; n < 256; n++) {
        uint32_t c = n;
        for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        crc_table[n] = c;
    }
}
static uint32_t crc(uint32_t c, const uint8_t *b, size_t n)
{
    for (size_t i = 0; i < n; i++) c = crc_table[(c ^ b[i]) & 0xFF] ^ (c >> 8);
    return c;
}
static void w32(FILE *f, uint32_t v)
{
    uint8_t b[4] = {(uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v};
    fwrite(b, 1, 4, f);
}
static void chunk(FILE *f, const char *type, const uint8_t *d, size_t n)
{
    w32(f, (uint32_t)n);
    fwrite(type, 1, 4, f);
    if (n) fwrite(d, 1, n, f);
    uint32_t c = crc(0xFFFFFFFFu, (const uint8_t *)type, 4);
    w32(f, crc(c, d, n) ^ 0xFFFFFFFFu);
}
static int write_png(const char *path, const uint8_t *rgba, int w, int h)
{
    size_t row = (size_t)w * 4 + 1, raw_len = row * h;
    uint8_t *raw = malloc(raw_len);
    size_t blocks = raw_len / 65535 + 1;
    uint8_t *z = malloc(raw_len + blocks * 5 + 6);
    if (!raw || !z) { free(raw); free(z); return -1; }
    for (int y = 0; y < h; y++) {
        raw[y * row] = 0;
        memcpy(raw + y * row + 1, rgba + (size_t)y * w * 4, (size_t)w * 4);
    }
    size_t o = 0;
    z[o++] = 0x78; z[o++] = 0x01;
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < raw_len; i++) { a = (a + raw[i]) % 65521; b = (b + a) % 65521; }
    for (size_t p = 0; p < raw_len || p == 0;) {
        size_t n = raw_len - p > 65535 ? 65535 : raw_len - p;
        z[o++] = p + n == raw_len;
        z[o++] = (uint8_t)n; z[o++] = (uint8_t)(n >> 8);
        z[o++] = (uint8_t)~n; z[o++] = (uint8_t)(~n >> 8);
        memcpy(z + o, raw + p, n);
        o += n; p += n;
        if (!n) break;
    }
    uint32_t ad = b << 16 | a;
    z[o++] = (uint8_t)(ad >> 24); z[o++] = (uint8_t)(ad >> 16); z[o++] = (uint8_t)(ad >> 8); z[o++] = (uint8_t)ad;

    FILE *f = fopen(path, "wb");
    if (!f) { free(raw); free(z); return -1; }
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    uint8_t ihdr[13] = {0};
    for (int i = 0; i < 4; i++) { ihdr[i] = (uint8_t)(w >> (24 - 8 * i)); ihdr[4 + i] = (uint8_t)(h >> (24 - 8 * i)); }
    ihdr[8] = 8; ihdr[9] = 6;
    chunk(f, "IHDR", ihdr, 13);
    chunk(f, "IDAT", z, o);
    chunk(f, "IEND", NULL, 0);
    fclose(f);
    free(raw);
    free(z);
    return 0;
}

/* ---- canvas ----------------------------------------------------------- */

typedef struct canvas { int w, h; uint8_t *px; } canvas;

static canvas canvas_new(int w, int h, uint8_t r, uint8_t g, uint8_t b)
{
    canvas c = {w, h, malloc((size_t)w * h * 4)};
    for (size_t i = 0; c.px && i < (size_t)w * h; i++) {
        c.px[4 * i] = r; c.px[4 * i + 1] = g; c.px[4 * i + 2] = b; c.px[4 * i + 3] = 255;
    }
    return c;
}

/* Blend the font's (white) glyph coverage tinted with rgb at pen (x,y top). */
static void draw_text(canvas *c, const bbfont_font *f, const char *s, int x, int y,
                      int dx, int dy, uint8_t r, uint8_t g, uint8_t b)
{
    uint32_t cp, prev = 0;
    int n;
    while ((n = bbfont_utf8_next(s, &cp)) > 0) {
        s += n;
        const bbfont_glyph *gl = bbfont_find_glyph(f, cp);
        if (!gl) continue;
        x += bbfont_kerning(f, prev, cp);
        prev = cp;
        int ox = x + gl->x_offset + dx, oy = y + gl->y_offset + dy;
        for (int j = 0; j < gl->h; j++) {
            for (int i = 0; i < gl->w; i++) {
                int px = ox + i, py = oy + j;
                if (px < 0 || py < 0 || px >= c->w || py >= c->h) continue;
                const uint8_t *src = f->rgba + ((size_t)(gl->y + j) * f->atlas_w + gl->x + i) * 4;
                uint32_t a = src[3] * src[0] / 255; /* coverage * intensity */
                uint8_t *d = c->px + ((size_t)py * c->w + px) * 4;
                d[0] = (uint8_t)((r * a + d[0] * (255 - a)) / 255);
                d[1] = (uint8_t)((g * a + d[1] * (255 - a)) / 255);
                d[2] = (uint8_t)((b * a + d[2] * (255 - a)) / 255);
            }
        }
        x += gl->advance;
    }
}

/* Alpha-weighted centroid of a glyph, relative to the pen (x) and line top (y). */
static int centroid(const bbfont_font *f, const bbfont_glyph *g, double *cx, double *cy)
{
    double sx = 0, sy = 0, sa = 0;
    for (int j = 0; j < g->h; j++)
        for (int i = 0; i < g->w; i++) {
            double a = f->rgba[((size_t)(g->y + j) * f->atlas_w + g->x + i) * 4 + 3];
            sx += a * (i + 0.5); sy += a * (j + 0.5); sa += a;
        }
    if (sa <= 0) return 0;
    *cx = g->x_offset + sx / sa;
    *cy = g->y_offset + sy / sa;
    return 1;
}

static void alignment(const bbfont_font *fill, const bbfont_font *outl, double *dx, double *dy)
{
    double tx = 0, ty = 0;
    int n = 0;
    for (size_t i = 0; i < fill->glyph_count; i++) {
        const bbfont_glyph *a = &fill->glyphs[i], *b = bbfont_find_glyph(outl, a->codepoint);
        double ax, ay, bx, by;
        if (!b || !centroid(fill, a, &ax, &ay) || !centroid(outl, b, &bx, &by)) continue;
        tx += ax - bx; ty += ay - by; n++;
    }
    *dx = n ? tx / n : 0;
    *dy = n ? ty / n : 0;
}

static int iround(double v) { return (int)(v < 0 ? v - 0.5 : v + 0.5); }

static void base_name(const char *full, char *out, size_t n)
{
    const char *b = full;
    for (const char *q = full; *q; q++) if (*q == '\\' || *q == '/') b = q + 1;
    snprintf(out, n, "%s", b);
    char *dot = strrchr(out, '.');
    if (dot) *dot = 0;
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: %s <sku_us dir> <out dir>\n", argv[0]);
        return 2;
    }
    crc_init();
    char path[1024], name[256];
    snprintf(path, sizeof path, "%s/Font.rpk", argv[1]);
    bbfont_rpk rpk;
    bbfont_status s = bbfont_rpk_load_file(&rpk, path);
    if (s) { fprintf(stderr, "%s: %s\n", path, bbfont_strerror(s)); return 1; }
    printf("Font.rpk: %zu bytes unpacked, %zu assets\n", rpk.len, rpk.count);

    for (size_t i = 0; i < rpk.count; i++) {
        const bbfont_asset *a = &rpk.assets[i];
        base_name(a->name, name, sizeof name);
        size_t nl = strlen(a->name);
        if (nl > 4 && !strcmp(a->name + nl - 4, ".gfn")) {
            bbfont_font f;
            s = bbfont_gfn_parse(&f, a->data, a->size);
            if (s) { printf("  %-20s %s\n", name, bbfont_strerror(s)); continue; }
            printf("  %-20s %dx%d gx=%d glyphs=%zu kerns=%zu line=%d asc=%d desc=%d base=%d ver=%08x\n",
                   name, f.atlas_w, f.atlas_h, f.gx_format, f.glyph_count, f.kern_count,
                   f.line_height, f.ascent, f.descent, f.baseline, f.version);
            canvas c = canvas_new(f.atlas_w, f.atlas_h, 40, 40, 60);
            for (size_t p = 0; p < (size_t)f.atlas_w * f.atlas_h; p++) {
                uint32_t al = f.rgba[4 * p + 3];
                for (int k = 0; k < 3; k++)
                    c.px[4 * p + k] = (uint8_t)((f.rgba[4 * p + k] * al + c.px[4 * p + k] * (255 - al)) / 255);
            }
            snprintf(path, sizeof path, "%s/%s.png", argv[2], name);
            write_png(path, c.px, c.w, c.h);
            free(c.px);
            bbfont_font_free(&f);
        } else if (nl > 4 && !strcmp(a->name + nl - 4, ".gsh")) {
            bbfont_image img;
            s = bbfont_gsh_parse(&img, a->data, a->size);
            printf("  %-20s %s", name, bbfont_strerror(s));
            if (!s) {
                printf(" %dx%d gx=%d", img.w, img.h, img.gx_format);
                snprintf(path, sizeof path, "%s/%s.png", argv[2], name);
                write_png(path, img.rgba, img.w, img.h);
            }
            printf("\n");
            bbfont_image_free(&img);
        }
    }

    /* Localized strings. */
    bbfont_loc loc;
    snprintf(path, sizeof path, "%s/pqrs.loc", argv[1]);
    s = bbfont_loc_load_file(&loc, path);
    char grade[4][128] = {{0}};
    if (s) {
        fprintf(stderr, "%s: %s\n", path, bbfont_strerror(s));
    } else {
        printf("pqrs.loc: %u sections x %u strings\n", loc.section_count, loc.string_count);
        static const char *keys[] = {"TUTORIAL_LIGHT_THROW", "TUTORIAL_MEDIUM_THROW",
                                     "TUTORIAL_HEAVY_THROW", "TUTORIAL_PERFECT_THROW",
                                     "TUTORIAL_GOOD_JOB", "TUTORIAL_HOW_THROW",
                                     "TUTORIAL_GOOD_THROW", "TUTORIAL_FAILED_THROW"};
        static const char *langs[] = {"en-us", "fr-us", "es-us"};
        for (size_t k = 0; k < sizeof keys / sizeof *keys; k++) {
            printf("  %-24s", keys[k]);
            for (int l = 0; l < 3; l++) {
                char buf[256];
                s = bbfont_loc_get(&loc, keys[k], langs[l], buf, sizeof buf);
                printf(" | %s", s ? bbfont_strerror(s) : buf);
                if (l == 0 && k < 4 && !s) snprintf(grade[k], sizeof grade[k], "%s", buf);
            }
            printf("\n");
        }
        char tiny[6];
        s = bbfont_loc_get(&loc, "TUTORIAL_HOW_THROW", "en-us", tiny, sizeof tiny);
        printf("  truncation test: \"%s\" (%s)\n", tiny, bbfont_strerror(s));
        bbfont_loc_free(&loc);
    }

    /* Render tests: Baveuse fill (red) over BaveuseOutline (white), like the
     * "HOW TO THROW" title. */
    static const char *sizes[] = {"Baveuse18", "Baveuse24", "Baveuse30", "Baveuse48", "Arial24"};
    for (int si = 0; si < 5; si++) {
        bbfont_font fill, outl;
        char fn[64], on[64];
        snprintf(fn, sizeof fn, "%s.gfn", sizes[si]);
        snprintf(on, sizeof on, "%sOutline.gfn", sizes[si]);
        const bbfont_asset *fa = bbfont_rpk_find(&rpk, fn), *oa = bbfont_rpk_find(&rpk, on);
        if (!fa || !oa || bbfont_gfn_parse(&fill, fa->data, fa->size)) continue;
        if (bbfont_gfn_parse(&outl, oa->data, oa->size)) { bbfont_font_free(&fill); continue; }
        double dx, dy;
        alignment(&fill, &outl, &dx, &dy);
        int idx = iround(dx), idy = iround(dy);
        printf("%s: outline offset to centre under fill: dx=%+.2f dy=%+.2f (use %+d,%+d)\n",
               sizes[si], dx, dy, idx, idy);

        const char *lines[8] = {"PERFECT!", "Light Medium Heavy", "HOW TO THROW",
                                grade[0], grade[1], grade[2], grade[3], "Good Job! 0123456789%"};
        int lh = fill.line_height + 8, wmax = 0;
        for (int l = 0; l < 8; l++) {
            int w = bbfont_measure_utf8(&outl, lines[l]);
            if (w > wmax) wmax = w;
        }
        canvas c = canvas_new(wmax + 40, lh * 8 + 20, 110, 170, 220);
        for (int l = 0; l < 8; l++) {
            int x = 20, y = 10 + l * lh;
            draw_text(&c, &outl, lines[l], x, y, idx, idy, 255, 255, 255);
            draw_text(&c, &fill, lines[l], x, y, 0, 0, 197, 54, 54);
        }
        snprintf(path, sizeof path, "%s/render_%s.png", argv[2], sizes[si]);
        write_png(path, c.px, c.w, c.h);
        free(c.px);
        bbfont_font_free(&fill);
        bbfont_font_free(&outl);
    }

    /* Robustness: truncated and garbage inputs must fail cleanly. */
    {
        int bad = 0;
        const bbfont_asset *a = bbfont_rpk_find(&rpk, "Baveuse30Outline.gfn");
        for (size_t cut = 0; a && cut < a->size; cut += 97) {
            bbfont_font f;
            if (bbfont_gfn_parse(&f, a->data, cut) == BBFONT_OK) { bad++; bbfont_font_free(&f); }
        }
        uint8_t junk[4096];
        uint32_t seed = 1;
        for (int t = 0; t < 2000; t++) {
            for (size_t i = 0; i < sizeof junk; i++) { seed = seed * 1103515245u + 12345u; junk[i] = (uint8_t)(seed >> 16); }
            junk[1] = 0xFB;
            uint8_t *o; size_t ol;
            if (!bbfont_refpack_decompress(junk, sizeof junk, &o, &ol)) free(o);
            memcpy(junk, "FntG", 4);
            bbfont_font f;
            if (!bbfont_gfn_parse(&f, junk, sizeof junk)) bbfont_font_free(&f);
            memcpy(junk, "LOCH", 4);
            bbfont_loc l;
            if (!bbfont_loc_load_mem(&l, junk, sizeof junk)) bbfont_loc_free(&l);
            memcpy(junk, "STRM", 4);
            bbfont_rpk r;
            if (!bbfont_rpk_load_mem(&r, junk, sizeof junk)) bbfont_rpk_free(&r);
        }
        printf("robustness: %d truncated gfn parses wrongly succeeded; fuzz loop survived\n", bad);
    }
    bbfont_rpk_free(&rpk);
    return 0;
}
