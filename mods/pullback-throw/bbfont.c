/*
 * bbfont: decoders for Boom Blox (Wii, RBKE69) fonts and localized strings.
 * See bbfont.h and docs/fonts.md.
 *
 * This file is part of boomblox-recomp, GPL-3.0-or-later.
 */
#include "bbfont.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Refuse absurd sizes from corrupt headers. */
#define BBFONT_MAX_ALLOC ((size_t)256 * 1024 * 1024)
#define BBFONT_MAX_DIM 4096

const char *bbfont_strerror(bbfont_status s)
{
    switch (s) {
    case BBFONT_OK: return "ok";
    case BBFONT_ERR_IO: return "i/o error";
    case BBFONT_ERR_NOMEM: return "out of memory";
    case BBFONT_ERR_FORMAT: return "bad or truncated data";
    case BBFONT_ERR_UNSUPPORTED: return "unsupported format";
    case BBFONT_ERR_NOT_FOUND: return "not found";
    case BBFONT_ERR_ARG: return "bad argument or buffer too small";
    }
    return "unknown error";
}

/* ---- byte helpers ----------------------------------------------------- */

static uint32_t be16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }
static uint32_t be24(const uint8_t *p) { return (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2]; }
static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}
static uint32_t le16(const uint8_t *p) { return (uint32_t)p[1] << 8 | p[0]; }
static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0];
}

/* off + n lies within len, without overflow. */
static int in_range(size_t len, size_t off, size_t n) { return off <= len && n <= len - off; }

static bbfont_status read_file(const char *path, uint8_t **out, size_t *out_len)
{
    *out = NULL;
    *out_len = 0;
    if (!path) return BBFONT_ERR_ARG;
    FILE *f = fopen(path, "rb");
    if (!f) return BBFONT_ERR_IO;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return BBFONT_ERR_IO; }
    long sz = ftell(f);
    if (sz < 0 || (unsigned long)sz > BBFONT_MAX_ALLOC || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return BBFONT_ERR_IO;
    }
    uint8_t *buf = malloc(sz ? (size_t)sz : 1);
    if (!buf) { fclose(f); return BBFONT_ERR_NOMEM; }
    if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) {
        free(buf);
        fclose(f);
        return BBFONT_ERR_IO;
    }
    fclose(f);
    *out = buf;
    *out_len = (size_t)sz;
    return BBFONT_OK;
}

/* ---- RefPack ---------------------------------------------------------- */

bbfont_status bbfont_refpack_decompress(const uint8_t *src, size_t len,
                                        uint8_t **out, size_t *out_len)
{
    if (!out || !out_len) return BBFONT_ERR_ARG;
    *out = NULL;
    *out_len = 0;
    if (!src || len < 5 || src[1] != 0xFB) return BBFONT_ERR_FORMAT;

    uint8_t flags = src[0];
    size_t n = ((flags & 0x80) || (flags & 0x04)) ? 4 : 3;
    size_t p = 2;
    if ((flags & 0x01) && !(flags & 0x04)) p += n; /* skip compressed size */
    if (!in_range(len, p, n)) return BBFONT_ERR_FORMAT;
    size_t size = 0;
    for (size_t i = 0; i < n; i++) size = size << 8 | src[p + i];
    p += n;
    if (size > BBFONT_MAX_ALLOC) return BBFONT_ERR_FORMAT;

    uint8_t *dst = malloc(size ? size : 1);
    if (!dst) return BBFONT_ERR_NOMEM;
    size_t o = 0;
    int done = 0;

    while (p < len && !done) {
        uint8_t b0 = src[p];
        size_t lit, cpy = 0, off = 0;
        if (b0 < 0x80) {
            if (!in_range(len, p, 2)) goto bad;
            uint8_t b1 = src[p + 1];
            p += 2;
            lit = b0 & 3;
            cpy = ((b0 >> 2) & 7) + 3;
            off = ((size_t)(b0 & 0x60) << 3) + b1 + 1;
        } else if (b0 < 0xC0) {
            if (!in_range(len, p, 3)) goto bad;
            uint8_t b1 = src[p + 1], b2 = src[p + 2];
            p += 3;
            lit = b1 >> 6;
            cpy = (b0 & 0x3F) + 4;
            off = ((size_t)(b1 & 0x3F) << 8) + b2 + 1;
        } else if (b0 < 0xE0) {
            if (!in_range(len, p, 4)) goto bad;
            uint8_t b1 = src[p + 1], b2 = src[p + 2], b3 = src[p + 3];
            p += 4;
            lit = b0 & 3;
            cpy = ((size_t)(b0 & 0x0C) << 6) + b3 + 5;
            off = ((size_t)(b0 & 0x10) << 12) + ((size_t)b1 << 8) + b2 + 1;
        } else if (b0 < 0xFC) {
            p += 1;
            lit = ((size_t)(b0 & 0x1F) + 1) * 4;
        } else {
            p += 1;
            lit = b0 & 3;
            done = 1;
        }
        if (!in_range(len, p, lit) || !in_range(size, o, lit)) goto bad;
        memcpy(dst + o, src + p, lit);
        p += lit;
        o += lit;
        if (cpy) {
            if (off > o || !in_range(size, o, cpy)) goto bad;
            for (size_t i = 0; i < cpy; i++, o++) dst[o] = dst[o - off];
        }
    }
    if (o != size) goto bad;
    *out = dst;
    *out_len = size;
    return BBFONT_OK;
bad:
    free(dst);
    return BBFONT_ERR_FORMAT;
}

/* ---- RPK -------------------------------------------------------------- */

static int tag_is(const uint8_t *p, const char *t) { return memcmp(p, t, 4) == 0; }

/* Walk the chunk list; with assets == NULL only counts ASET records. */
static bbfont_status rpk_walk(const uint8_t *b, size_t len, bbfont_asset *assets, size_t *count)
{
    size_t end = be32(b + 4);
    if (end > len) end = len;
    size_t p = 8, n = 0;
    while (p + 8 <= end) {
        const uint8_t *c = b + p;
        size_t sz = be32(c + 4);
        if (tag_is(c, "AGRP")) { /* group: header, then children inline */
            p += 8;
            continue;
        }
        if (sz < 8 || !in_range(end, p, sz)) return BBFONT_ERR_FORMAT;
        if (tag_is(c, "ASET")) {
            if (sz < 0x28) return BBFONT_ERR_FORMAT;
            size_t off = be32(c + 0x18), asz = be32(c + 0x1C), name = be32(c + 0x20);
            if (!in_range(len, off, asz) || name >= len ||
                !memchr(b + name, 0, len - name))
                return BBFONT_ERR_FORMAT;
            if (assets) {
                assets[n].name = (const char *)(b + name);
                assets[n].hash = be32(c + 0x08);
                assets[n].type = be32(c + 0x0C);
                assets[n].data = b + off;
                assets[n].size = asz;
            }
            n++;
        }
        p += sz; /* GHDR, STRS and anything unknown are skipped */
    }
    *count = n;
    return BBFONT_OK;
}

bbfont_status bbfont_rpk_load_mem(bbfont_rpk *rpk, const uint8_t *src, size_t len)
{
    if (!rpk) return BBFONT_ERR_ARG;
    memset(rpk, 0, sizeof *rpk);
    if (!src) return BBFONT_ERR_ARG;

    uint8_t *buf;
    size_t blen;
    if (len >= 8 && tag_is(src, "STRM")) {
        buf = malloc(len);
        if (!buf) return BBFONT_ERR_NOMEM;
        memcpy(buf, src, len);
        blen = len;
    } else {
        bbfont_status s = bbfont_refpack_decompress(src, len, &buf, &blen);
        if (s) return s;
    }
    if (blen < 8 || !tag_is(buf, "STRM")) { free(buf); return BBFONT_ERR_FORMAT; }

    size_t n = 0;
    bbfont_status s = rpk_walk(buf, blen, NULL, &n);
    if (s) { free(buf); return s; }
    bbfont_asset *a = calloc(n ? n : 1, sizeof *a);
    if (!a) { free(buf); return BBFONT_ERR_NOMEM; }
    rpk_walk(buf, blen, a, &n);
    rpk->buf = buf;
    rpk->len = blen;
    rpk->assets = a;
    rpk->count = n;
    return BBFONT_OK;
}

bbfont_status bbfont_rpk_load_file(bbfont_rpk *rpk, const char *path)
{
    if (!rpk) return BBFONT_ERR_ARG;
    memset(rpk, 0, sizeof *rpk);
    uint8_t *raw;
    size_t len;
    bbfont_status s = read_file(path, &raw, &len);
    if (s) return s;
    s = bbfont_rpk_load_mem(rpk, raw, len);
    free(raw);
    return s;
}

void bbfont_rpk_free(bbfont_rpk *rpk)
{
    if (!rpk) return;
    free(rpk->buf);
    free(rpk->assets);
    memset(rpk, 0, sizeof *rpk);
}

static int ieq(const char *a, const char *b)
{
    for (;; a++, b++) {
        int ca = (unsigned char)*a, cb = (unsigned char)*b;
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return 0;
        if (!ca) return 1;
    }
}

const bbfont_asset *bbfont_rpk_find(const bbfont_rpk *rpk, const char *name)
{
    if (!rpk || !name) return NULL;
    for (size_t i = 0; i < rpk->count; i++) {
        const char *full = rpk->assets[i].name, *base = full;
        for (const char *q = full; *q; q++)
            if (*q == '\\' || *q == '/') base = q + 1;
        if (ieq(full, name) || ieq(base, name)) return &rpk->assets[i];
    }
    return NULL;
}

/* ---- GX texture decoding --------------------------------------------- */

static void tile_dims(int fmt, int *tw, int *th, int *bits)
{
    switch (fmt) {
    case BBFONT_GX_I4: case BBFONT_GX_C4: case BBFONT_GX_CMPR: *tw = 8; *th = 8; *bits = 4; break;
    case BBFONT_GX_I8: case BBFONT_GX_IA4: case BBFONT_GX_C8: *tw = 8; *th = 4; *bits = 8; break;
    case BBFONT_GX_IA8: case BBFONT_GX_RGB565: case BBFONT_GX_RGB5A3: *tw = 4; *th = 4; *bits = 16; break;
    case BBFONT_GX_RGBA8: *tw = 4; *th = 4; *bits = 32; break;
    default: *tw = *th = *bits = 0; break;
    }
}

size_t bbfont_gx_size(int fmt, int w, int h)
{
    int tw, th, bits;
    tile_dims(fmt, &tw, &th, &bits);
    if (!tw || w <= 0 || h <= 0 || w > BBFONT_MAX_DIM || h > BBFONT_MAX_DIM) return 0;
    size_t bw = (size_t)(w + tw - 1) / tw, bh = (size_t)(h + th - 1) / th;
    return bw * bh * (size_t)(tw * th * bits / 8);
}

static void put(uint8_t *o, uint32_t r, uint32_t g, uint32_t b, uint32_t a)
{
    o[0] = (uint8_t)r; o[1] = (uint8_t)g; o[2] = (uint8_t)b; o[3] = (uint8_t)a;
}

static void decode16(uint32_t v, int fmt, uint8_t *o)
{
    if (fmt == BBFONT_TLUT_IA8) { /* byte0 alpha, byte1 intensity */
        uint32_t a = v >> 8, i = v & 0xFF;
        put(o, i, i, i, a);
    } else if (fmt == BBFONT_TLUT_RGB565) {
        uint32_t r = (v >> 11) & 31, g = (v >> 5) & 63, b = v & 31;
        put(o, r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2, 255);
    } else { /* RGB5A3 */
        if (v & 0x8000) {
            uint32_t r = (v >> 10) & 31, g = (v >> 5) & 31, b = v & 31;
            put(o, r << 3 | r >> 2, g << 3 | g >> 2, b << 3 | b >> 2, 255);
        } else {
            uint32_t a = (v >> 12) & 7, r = (v >> 8) & 15, g = (v >> 4) & 15, b = v & 15;
            put(o, r * 17, g * 17, b * 17, a << 5 | a << 2 | a >> 1);
        }
    }
}

static void cmpr_block(const uint8_t *s, uint8_t *dst, int stride, int x0, int y0, int w, int h)
{
    uint32_t c0 = be16(s), c1 = be16(s + 2);
    uint8_t pal[4][4];
    decode16(c0, BBFONT_TLUT_RGB565, pal[0]);
    decode16(c1, BBFONT_TLUT_RGB565, pal[1]);
    for (int k = 0; k < 3; k++) {
        if (c0 > c1) {
            pal[2][k] = (uint8_t)((2 * pal[0][k] + pal[1][k]) / 3);
            pal[3][k] = (uint8_t)((pal[0][k] + 2 * pal[1][k]) / 3);
        } else {
            pal[2][k] = (uint8_t)((pal[0][k] + pal[1][k]) / 2);
            pal[3][k] = pal[2][k];
        }
    }
    pal[2][3] = 255;
    pal[3][3] = c0 > c1 ? 255 : 0;
    for (int y = 0; y < 4; y++) {
        uint8_t bits = s[4 + y];
        for (int x = 0; x < 4; x++) {
            int px = x0 + x, py = y0 + y;
            int idx = (bits >> (6 - 2 * x)) & 3;
            if (px < w && py < h) memcpy(dst + ((size_t)py * stride + px) * 4, pal[idx], 4);
        }
    }
}

bbfont_status bbfont_gx_decode(int fmt, const uint8_t *src, size_t src_len, int w, int h,
                               const uint8_t *pal, int pal_count, int tlut_fmt, uint8_t *out)
{
    if (!src || !out || w <= 0 || h <= 0) return BBFONT_ERR_ARG;
    int tw, th, bits;
    tile_dims(fmt, &tw, &th, &bits);
    if (!tw) return BBFONT_ERR_UNSUPPORTED;
    size_t need = bbfont_gx_size(fmt, w, h);
    if (!need) return BBFONT_ERR_ARG;
    if (src_len < need) return BBFONT_ERR_FORMAT;
    if ((fmt == BBFONT_GX_C4 || fmt == BBFONT_GX_C8) && (!pal || pal_count <= 0))
        return BBFONT_ERR_ARG;
    if (tlut_fmt < 0 || tlut_fmt > 2) return BBFONT_ERR_ARG;

    memset(out, 0, (size_t)w * h * 4);
    int bw = (w + tw - 1) / tw, bh = (h + th - 1) / th;
    size_t tile_bytes = (size_t)tw * th * bits / 8;
    const uint8_t *s = src;

    for (int by = 0; by < bh; by++) {
        for (int bx = 0; bx < bw; bx++, s += tile_bytes) {
            if (fmt == BBFONT_GX_CMPR) {
                for (int sub = 0; sub < 4; sub++)
                    cmpr_block(s + sub * 8, out, w, bx * 8 + (sub & 1) * 4,
                               by * 8 + (sub >> 1) * 4, w, h);
                continue;
            }
            for (int y = 0; y < th; y++) {
                for (int x = 0; x < tw; x++) {
                    int px = bx * tw + x, py = by * th + y;
                    int i = y * tw + x;
                    uint8_t px4[4];
                    switch (fmt) {
                    case BBFONT_GX_I4: {
                        uint32_t v = (s[i / 2] >> ((i & 1) ? 0 : 4)) & 15;
                        put(px4, v * 17, v * 17, v * 17, v * 17);
                        break;
                    }
                    case BBFONT_GX_I8: put(px4, s[i], s[i], s[i], s[i]); break;
                    case BBFONT_GX_IA4: {
                        uint32_t a = s[i] >> 4, v = s[i] & 15;
                        put(px4, v * 17, v * 17, v * 17, a * 17);
                        break;
                    }
                    case BBFONT_GX_IA8: decode16(be16(s + 2 * i), BBFONT_TLUT_IA8, px4); break;
                    case BBFONT_GX_RGB565: decode16(be16(s + 2 * i), BBFONT_TLUT_RGB565, px4); break;
                    case BBFONT_GX_RGB5A3: decode16(be16(s + 2 * i), BBFONT_TLUT_RGB5A3, px4); break;
                    case BBFONT_GX_RGBA8: /* 32 bytes of AR pairs, then 32 bytes of GB */
                        put(px4, s[2 * i + 1], s[32 + 2 * i], s[32 + 2 * i + 1], s[2 * i]);
                        break;
                    case BBFONT_GX_C4:
                    case BBFONT_GX_C8: {
                        int idx = fmt == BBFONT_GX_C4 ? (s[i / 2] >> ((i & 1) ? 0 : 4)) & 15 : s[i];
                        if (idx < pal_count) decode16(be16(pal + 2 * idx), tlut_fmt, px4);
                        else put(px4, 0, 0, 0, 0);
                        break;
                    }
                    default: return BBFONT_ERR_UNSUPPORTED;
                    }
                    if (px < w && py < h) memcpy(out + ((size_t)py * w + px) * 4, px4, 4);
                }
            }
        }
    }
    return BBFONT_OK;
}

/* ---- EA shape records (shared by GFN textures and GSH icons) --------- */

/* A 16-byte record header: u8 type, u24 offset to the next record (0 =
 * last), u16 w, u16 h, u16 cx, u16 cy, u16 x/flags, u16 y/mip count. The
 * image's low type nibble is its GXTexFmt (0x18 = C4, 0x19 = C8). A
 * following palette record (type 0x30 or 0x33) holds IA8 TLUT entries. */
typedef struct shape_rec {
    uint8_t type;
    size_t next;
    int w, h;
    const uint8_t *data;
    size_t data_len;
} shape_rec;

static bbfont_status shape_read(const uint8_t *b, size_t len, size_t off, shape_rec *r)
{
    if (!in_range(len, off, 16)) return BBFONT_ERR_FORMAT;
    const uint8_t *h = b + off;
    r->type = h[0];
    r->next = be24(h + 1);
    r->w = (int)be16(h + 4);
    r->h = (int)be16(h + 6);
    r->data = h + 16;
    size_t end = r->next ? off + r->next : len;
    if (r->next && (r->next < 16 || end > len)) return BBFONT_ERR_FORMAT;
    r->data_len = end - off - 16;
    if (r->w <= 0 || r->h <= 0 || r->w > BBFONT_MAX_DIM || r->h > BBFONT_MAX_DIM)
        return BBFONT_ERR_FORMAT;
    return BBFONT_OK;
}

/* Decode the image record at `off` (and its palette, if indexed). */
static bbfont_status shape_decode(const uint8_t *b, size_t len, size_t off,
                                  int *w, int *h, int *gx, uint8_t **rgba)
{
    shape_rec img;
    bbfont_status s = shape_read(b, len, off, &img);
    if (s) return s;
    int fmt = img.type & 0x0F;
    if (!bbfont_gx_size(fmt, img.w, img.h)) return BBFONT_ERR_UNSUPPORTED;

    const uint8_t *pal = NULL;
    int pal_count = 0;
    if (fmt == BBFONT_GX_C4 || fmt == BBFONT_GX_C8) {
        if (!img.next) return BBFONT_ERR_FORMAT;
        shape_rec p;
        s = shape_read(b, len, off + img.next, &p);
        if (s) return s;
        if ((p.type & 0xF0) != 0x30) return BBFONT_ERR_UNSUPPORTED;
        pal = p.data;
        pal_count = p.w * p.h;
        if ((size_t)pal_count * 2 > p.data_len) pal_count = (int)(p.data_len / 2);
        if (pal_count <= 0) return BBFONT_ERR_FORMAT;
    }
    uint8_t *out = malloc((size_t)img.w * img.h * 4);
    if (!out) return BBFONT_ERR_NOMEM;
    s = bbfont_gx_decode(fmt, img.data, img.data_len, img.w, img.h, pal, pal_count,
                         BBFONT_TLUT_IA8, out);
    if (s) { free(out); return s; }
    *w = img.w;
    *h = img.h;
    *gx = fmt;
    *rgba = out;
    return BBFONT_OK;
}

/* ---- GFN -------------------------------------------------------------- */

#define GFN_HDR 0x80
#define GFN_GLYPH 16

void bbfont_font_free(bbfont_font *f)
{
    if (!f) return;
    free(f->rgba);
    free(f->glyphs);
    free(f->kerns);
    memset(f, 0, sizeof *f);
}

bbfont_status bbfont_gfn_parse(bbfont_font *f, const uint8_t *d, size_t len)
{
    if (!f) return BBFONT_ERR_ARG;
    memset(f, 0, sizeof *f);
    if (!d) return BBFONT_ERR_ARG;
    if (len < GFN_HDR || memcmp(d, "FntG", 4) != 0) return BBFONT_ERR_FORMAT;

    size_t count = be16(d + 0x0A);
    size_t goff = be32(d + 0x14), koff = be32(d + 0x18), toff = be32(d + 0x1C);
    if (!in_range(len, goff, count * GFN_GLYPH)) return BBFONT_ERR_FORMAT;

    f->version = be32(d + 0x04);
    f->ascent = (int)((be32(d + 0x10) >> 8) & 0xFF);
    f->descent = (int)(be32(d + 0x10) & 0xFF);
    f->line_height = (int)be32(d + 0x24);
    if (f->line_height < 0 || f->line_height > BBFONT_MAX_DIM) return BBFONT_ERR_FORMAT;

    bbfont_status s;
    /* Kerning: u32 count, then {u16 second, s8 amount, u8 first&0xFF}. */
    size_t kc = 0;
    if (koff && in_range(len, koff, 4)) {
        kc = be32(d + koff);
        if (kc > 0xFFFF || !in_range(len, koff + 4, kc * 4)) kc = 0;
    }
    f->glyphs = calloc(count ? count : 1, sizeof *f->glyphs);
    f->kerns = calloc(kc ? kc : 1, sizeof *f->kerns);
    if (!f->glyphs || !f->kerns) { s = BBFONT_ERR_NOMEM; goto fail; }
    for (size_t i = 0; i < kc; i++) {
        const uint8_t *k = d + koff + 4 + i * 4;
        f->kerns[i].second = be16(k);
        f->kerns[i].amount = (int8_t)k[2];
    }
    f->kern_count = kc;

    s = shape_decode(d, len, toff, &f->atlas_w, &f->atlas_h, &f->gx_format, &f->rgba);
    if (s) goto fail;

    for (size_t i = 0; i < count; i++) {
        const uint8_t *g = d + goff + i * GFN_GLYPH;
        bbfont_glyph *o = &f->glyphs[i];
        o->codepoint = be16(g);
        o->w = g[2];
        o->h = g[3];
        o->x = (int)be16(g + 4);
        o->y = (int)be16(g + 6);
        o->x_offset = (int16_t)be16(g + 8);
        o->y_offset = g[10];
        o->kern_count = g[11];
        o->kern_first = (uint16_t)be16(g + 12);
        o->advance = (int16_t)be16(g + 14);
        if ((size_t)o->kern_first + o->kern_count > kc) o->kern_first = o->kern_count = 0;
        if (o->x + o->w > f->atlas_w || o->y + o->h > f->atlas_h) {
            s = BBFONT_ERR_FORMAT;
            goto fail;
        }
    }
    f->glyph_count = count;
    const bbfont_glyph *a = bbfont_find_glyph(f, 'A');
    f->baseline = a ? a->y_offset + a->h : f->ascent;
    return BBFONT_OK;
fail:
    bbfont_font_free(f);
    return s;
}

const bbfont_glyph *bbfont_find_glyph(const bbfont_font *f, uint32_t cp)
{
    if (!f || !f->glyphs) return NULL;
    /* Stored in ascending order; fall back to a scan if that ever fails. */
    size_t lo = 0, hi = f->glyph_count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        uint32_t c = f->glyphs[mid].codepoint;
        if (c == cp) return &f->glyphs[mid];
        if (c < cp) lo = mid + 1; else hi = mid;
    }
    for (size_t i = 0; i < f->glyph_count; i++)
        if (f->glyphs[i].codepoint == cp) return &f->glyphs[i];
    return NULL;
}

int bbfont_kerning(const bbfont_font *f, uint32_t first, uint32_t second)
{
    const bbfont_glyph *g = bbfont_find_glyph(f, first);
    if (!g || !second) return 0;
    for (unsigned i = 0; i < g->kern_count; i++) {
        const bbfont_kern *k = &f->kerns[g->kern_first + i];
        if (k->second == second) return k->amount;
    }
    return 0;
}

int bbfont_utf8_next(const char *str, uint32_t *cp)
{
    const unsigned char *s = (const unsigned char *)str;
    if (!s || !s[0]) { if (cp) *cp = 0; return 0; }
    uint32_t c = s[0];
    int n = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 0;
    if (n == 1) { if (cp) *cp = c; return 1; }
    if (n == 0) { if (cp) *cp = 0xFFFD; return 1; }
    c &= 0x3F >> (n - 1);
    for (int i = 1; i < n; i++) {
        if ((s[i] & 0xC0) != 0x80) { if (cp) *cp = 0xFFFD; return 1; }
        c = c << 6 | (s[i] & 0x3F);
    }
    if (cp) *cp = c;
    return n;
}

int bbfont_measure_utf8(const bbfont_font *f, const char *s)
{
    if (!f || !s) return 0;
    int w = 0;
    uint32_t prev = 0, cp;
    int n;
    while ((n = bbfont_utf8_next(s, &cp)) > 0) {
        s += n;
        const bbfont_glyph *g = bbfont_find_glyph(f, cp);
        if (!g) continue;
        w += bbfont_kerning(f, prev, cp) + g->advance;
        prev = cp;
    }
    return w;
}

/* ---- GSH -------------------------------------------------------------- */

void bbfont_image_free(bbfont_image *img)
{
    if (!img) return;
    free(img->rgba);
    memset(img, 0, sizeof *img);
}

/* "SHPG", u32 file size (little-endian), u32 image count (big-endian),
 * 4-char id, then per image an 8-byte directory entry {char name[4], u32
 * offset (BE)} pointing at an EA shape record. */
bbfont_status bbfont_gsh_parse(bbfont_image *img, const uint8_t *d, size_t len)
{
    if (!img) return BBFONT_ERR_ARG;
    memset(img, 0, sizeof *img);
    if (!d) return BBFONT_ERR_ARG;
    if (len < 0x18 || memcmp(d, "SHPG", 4) != 0) return BBFONT_ERR_FORMAT;
    if (be32(d + 8) < 1) return BBFONT_ERR_NOT_FOUND;
    size_t off = be32(d + 0x14);
    return shape_decode(d, len, off, &img->w, &img->h, &img->gx_format, &img->rgba);
}

/* ---- LOC -------------------------------------------------------------- */

void bbfont_loc_free(bbfont_loc *loc)
{
    if (!loc) return;
    free(loc->buf);
    memset(loc, 0, sizeof *loc);
}

/* Section `i`: returns its base offset and size, or 0 on bad data. */
static int loc_section(const bbfont_loc *loc, uint32_t i, size_t *base, size_t *size, uint32_t *n)
{
    if (i >= loc->section_count) return 0;
    size_t b = le32(loc->buf + 0x10 + 4 * (size_t)i);
    if (!in_range(loc->len, b, 16) || memcmp(loc->buf + b, "LOCL", 4) != 0) return 0;
    size_t sz = le32(loc->buf + b + 4);
    uint32_t cnt = le32(loc->buf + b + 12);
    if (!in_range(loc->len, b, sz) || sz < 16 || (sz - 16) / 4 < cnt) return 0;
    *base = b;
    *size = sz;
    *n = cnt;
    return 1;
}

bbfont_status bbfont_loc_load_mem(bbfont_loc *loc, const uint8_t *src, size_t len)
{
    if (!loc) return BBFONT_ERR_ARG;
    memset(loc, 0, sizeof *loc);
    if (!src) return BBFONT_ERR_ARG;
    if (len < 0x10 || memcmp(src, "LOCH", 4) != 0) return BBFONT_ERR_FORMAT;
    uint32_t sections = le32(src + 0x0C);
    if (sections == 0 || sections > 64 || !in_range(len, 0x10, 4 * (size_t)sections))
        return BBFONT_ERR_FORMAT;
    loc->buf = malloc(len);
    if (!loc->buf) return BBFONT_ERR_NOMEM;
    memcpy(loc->buf, src, len);
    loc->len = len;
    loc->section_count = sections;
    for (uint32_t i = 0; i < sections; i++) {
        size_t b, sz;
        uint32_t n;
        if (!loc_section(loc, i, &b, &sz, &n) || (i && n != loc->string_count)) {
            bbfont_loc_free(loc);
            return BBFONT_ERR_FORMAT;
        }
        loc->string_count = n;
    }
    return BBFONT_OK;
}

bbfont_status bbfont_loc_load_file(bbfont_loc *loc, const char *path)
{
    if (!loc) return BBFONT_ERR_ARG;
    memset(loc, 0, sizeof *loc);
    uint8_t *raw;
    size_t len;
    bbfont_status s = read_file(path, &raw, &len);
    if (s) return s;
    s = bbfont_loc_load_mem(loc, raw, len);
    free(raw);
    return s;
}

int bbfont_loc_language_index(const char *lang)
{
    static const char *const names[] = {"keys", "en-us", "fr-us", "es-us"};
    if (!lang) return -1;
    for (int i = 0; i < 4; i++)
        if (ieq(lang, names[i])) return i;
    return -1;
}

/* UTF-16LE string `idx` of a section: pointer and length in code units. */
static int loc_string(const bbfont_loc *loc, uint32_t sec, uint32_t idx,
                      const uint8_t **str, size_t *units)
{
    size_t b, sz;
    uint32_t n;
    if (!loc_section(loc, sec, &b, &sz, &n) || idx >= n) return 0;
    size_t o = le32(loc->buf + b + 16 + 4 * (size_t)idx);
    if (o >= sz) return 0;
    const uint8_t *p = loc->buf + b + o;
    size_t max = (sz - o) / 2, u = 0;
    while (u < max && le16(p + 2 * u)) u++;
    if (u == max) return 0; /* unterminated */
    *str = p;
    *units = u;
    return 1;
}

static bbfont_status utf16_to_utf8(const uint8_t *p, size_t units, char *out, size_t out_size)
{
    if (!out || !out_size) return BBFONT_ERR_ARG;
    size_t o = 0;
    for (size_t i = 0; i < units; i++) {
        uint32_t c = le16(p + 2 * i);
        if (c >= 0xD800 && c < 0xDC00 && i + 1 < units) {
            uint32_t c2 = le16(p + 2 * (i + 1));
            if (c2 >= 0xDC00 && c2 < 0xE000) {
                c = 0x10000 + ((c - 0xD800) << 10) + (c2 - 0xDC00);
                i++;
            } else c = 0xFFFD;
        } else if (c >= 0xD800 && c < 0xE000) c = 0xFFFD;
        char tmp[4];
        size_t n;
        if (c < 0x80) { tmp[0] = (char)c; n = 1; }
        else if (c < 0x800) { tmp[0] = (char)(0xC0 | c >> 6); tmp[1] = (char)(0x80 | (c & 0x3F)); n = 2; }
        else if (c < 0x10000) {
            tmp[0] = (char)(0xE0 | c >> 12); tmp[1] = (char)(0x80 | ((c >> 6) & 0x3F));
            tmp[2] = (char)(0x80 | (c & 0x3F)); n = 3;
        } else {
            tmp[0] = (char)(0xF0 | c >> 18); tmp[1] = (char)(0x80 | ((c >> 12) & 0x3F));
            tmp[2] = (char)(0x80 | ((c >> 6) & 0x3F)); tmp[3] = (char)(0x80 | (c & 0x3F)); n = 4;
        }
        if (o + n >= out_size) { out[o] = 0; return BBFONT_ERR_ARG; }
        memcpy(out + o, tmp, n);
        o += n;
    }
    out[o] = 0;
    return BBFONT_OK;
}

bbfont_status bbfont_loc_get_index(const bbfont_loc *loc, uint32_t section, uint32_t index,
                                   char *out, size_t out_size)
{
    if (out && out_size) out[0] = 0;
    if (!loc || !loc->buf || !out || !out_size) return BBFONT_ERR_ARG;
    const uint8_t *p;
    size_t u;
    if (section >= loc->section_count || index >= loc->string_count) return BBFONT_ERR_NOT_FOUND;
    if (!loc_string(loc, section, index, &p, &u)) return BBFONT_ERR_FORMAT;
    return utf16_to_utf8(p, u, out, out_size);
}

bbfont_status bbfont_loc_get(const bbfont_loc *loc, const char *key, const char *lang,
                             char *out, size_t out_size)
{
    if (out && out_size) out[0] = 0;
    if (!loc || !loc->buf || !key || !out || !out_size) return BBFONT_ERR_ARG;
    int sec = bbfont_loc_language_index(lang);
    if (sec < 0 || (uint32_t)sec >= loc->section_count) return BBFONT_ERR_NOT_FOUND;
    size_t klen = strlen(key);
    for (uint32_t i = 0; i < loc->string_count; i++) {
        const uint8_t *p;
        size_t u;
        if (!loc_string(loc, 0, i, &p, &u) || u != klen) continue;
        size_t j = 0;
        while (j < u && le16(p + 2 * j) == (unsigned char)key[j]) j++;
        if (j == u) return bbfont_loc_get_index(loc, (uint32_t)sec, i, out, out_size);
    }
    return BBFONT_ERR_NOT_FOUND;
}
