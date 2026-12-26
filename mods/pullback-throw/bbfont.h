/*
 * bbfont: decoders for Boom Blox (Wii, RBKE69) fonts and localized strings.
 *
 * Reads the game's own files at runtime; nothing from the disc is embedded.
 * Formats are described in docs/fonts.md.
 *
 *   .rpk  EA RefPack-compressed asset pack (STRM/AGRP/GHDR/ASET/STRS chunks)
 *   .gfn  "FntG" bitmap font: glyph table, kerning table, EA shape texture
 *         (GX C4 atlas + IA8 palette)
 *   .gsh  "SHPG" EA shape file (icons such as ui_wii_button_a-.gsh)
 *   .loc  "LOCH" string table: key section + one section per language
 *
 * C11, libc only. Every function bounds-checks its input and returns a
 * bbfont_status; on failure outputs are left zeroed and nothing leaks.
 *
 * This file is part of boomblox-recomp, GPL-3.0-or-later.
 */
#ifndef BBFONT_H
#define BBFONT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum bbfont_status {
    BBFONT_OK = 0,
    BBFONT_ERR_IO,          /* file could not be opened or read */
    BBFONT_ERR_NOMEM,       /* allocation failed */
    BBFONT_ERR_FORMAT,      /* bad magic, truncated or inconsistent data */
    BBFONT_ERR_UNSUPPORTED, /* valid but a texture format we do not decode */
    BBFONT_ERR_NOT_FOUND,   /* asset, key or language not present */
    BBFONT_ERR_ARG          /* NULL or out-of-range argument */
} bbfont_status;

const char *bbfont_strerror(bbfont_status s);

/* ---- RefPack ---------------------------------------------------------- */

/* Decompress an EA RefPack stream (first bytes xx FB). On success *out is a
 * malloc'd buffer of *out_len bytes; free() it. */
bbfont_status bbfont_refpack_decompress(const uint8_t *src, size_t src_len,
                                        uint8_t **out, size_t *out_len);

/* ---- RPK asset packs -------------------------------------------------- */

typedef struct bbfont_asset {
    const char *name;     /* full name inside the pack, e.g. ".\temp\...\Baveuse30.gfn" */
    uint32_t hash;        /* name hash as stored (algorithm unknown) */
    uint32_t type;        /* asset type id: 0x7AD1 gsh, 0x7BA6 gfn, 0x6E39 gly */
    const uint8_t *data;  /* points into bbfont_rpk.buf */
    size_t size;
} bbfont_asset;

typedef struct bbfont_rpk {
    uint8_t *buf;         /* decompressed pack, owned */
    size_t len;
    bbfont_asset *assets; /* owned */
    size_t count;
} bbfont_rpk;

/* Load from memory (the bytes may be RefPack-compressed or already plain;
 * the input is copied/decompressed, the caller keeps ownership of src). */
bbfont_status bbfont_rpk_load_mem(bbfont_rpk *rpk, const uint8_t *src, size_t len);
bbfont_status bbfont_rpk_load_file(bbfont_rpk *rpk, const char *path);
void bbfont_rpk_free(bbfont_rpk *rpk);

/* Find an asset by name. Matches the full stored name or just the file
 * name after the last '\' or '/', case-insensitively ("Baveuse30Outline.gfn"). */
const bbfont_asset *bbfont_rpk_find(const bbfont_rpk *rpk, const char *name);

/* ---- GX textures ------------------------------------------------------ */

/* GX texture format ids (GXTexFmt). C4/C8 need a palette. */
enum {
    BBFONT_GX_I4 = 0x0, BBFONT_GX_I8 = 0x1, BBFONT_GX_IA4 = 0x2,
    BBFONT_GX_IA8 = 0x3, BBFONT_GX_RGB565 = 0x4, BBFONT_GX_RGB5A3 = 0x5,
    BBFONT_GX_RGBA8 = 0x6, BBFONT_GX_C4 = 0x8, BBFONT_GX_C8 = 0x9,
    BBFONT_GX_CMPR = 0xE
};
/* GX TLUT formats (GXTlutFmt). */
enum { BBFONT_TLUT_IA8 = 0, BBFONT_TLUT_RGB565 = 1, BBFONT_TLUT_RGB5A3 = 2 };

/* Number of bytes a w x h image of the given GX format occupies (tiles
 * rounded up), or 0 for an unknown format. */
size_t bbfont_gx_size(int gx_fmt, int w, int h);

/* Decode a tiled GX texture to RGBA8 (row-major, 4 bytes per pixel, caller
 * buffer of w*h*4). For C4/C8 pass the big-endian palette (pal_count u16
 * entries) and its TLUT format; indexes past pal_count decode as 0. */
bbfont_status bbfont_gx_decode(int gx_fmt, const uint8_t *src, size_t src_len,
                               int w, int h, const uint8_t *pal, int pal_count,
                               int tlut_fmt, uint8_t *rgba_out);

/* ---- GFN fonts -------------------------------------------------------- */

typedef struct bbfont_glyph {
    uint32_t codepoint;   /* UCS-2 code */
    int x, y, w, h;       /* rectangle in the atlas, pixels */
    int x_offset;         /* left of bitmap relative to pen x */
    int y_offset;         /* top of bitmap relative to the line's top */
    int advance;          /* pen advance in pixels */
    uint16_t kern_first;  /* index into bbfont_font.kerns */
    uint16_t kern_count;
} bbfont_glyph;

typedef struct bbfont_kern {
    uint32_t second;      /* following character (0 = empty slot) */
    int amount;           /* added to the advance, pixels */
} bbfont_kern;

typedef struct bbfont_font {
    int atlas_w, atlas_h;
    uint8_t *rgba;        /* atlas_w*atlas_h*4, white with alpha coverage; owned */
    int gx_format;        /* source texture format (C4 for every shipped font) */
    int line_height;      /* header +0x24 for plain fonts: tallest y_offset+h */
    int ascent;           /* header +0x10 high byte: baseline is near ascent+1..2 */
    int descent;          /* header +0x10 low byte */
    int baseline;         /* bottom of 'A' (y_offset+h), or ascent if no 'A' */
    uint32_t version;     /* header +0x04, raw */
    bbfont_glyph *glyphs; /* sorted by codepoint as stored; owned */
    size_t glyph_count;
    bbfont_kern *kerns;   /* owned */
    size_t kern_count;
} bbfont_font;

/* Parse a .gfn asset (pass bbfont_asset.data/size). Copies what it needs;
 * the input may be freed afterwards. */
bbfont_status bbfont_gfn_parse(bbfont_font *font, const uint8_t *data, size_t len);
void bbfont_font_free(bbfont_font *font);

/* Glyph for a codepoint, or NULL. */
const bbfont_glyph *bbfont_find_glyph(const bbfont_font *font, uint32_t cp);

/* Kerning adjustment between two characters (usually 0: the shipped fonts
 * carry almost no real pairs). */
int bbfont_kerning(const bbfont_font *font, uint32_t first, uint32_t second);

/* Width in pixels of a UTF-8 string drawn on one line (sum of advances plus
 * kerning; unknown characters are skipped). */
int bbfont_measure_utf8(const bbfont_font *font, const char *utf8);

/* Decode one UTF-8 code point; returns bytes consumed (0 at end of string).
 * Invalid sequences decode as U+FFFD and consume one byte. */
int bbfont_utf8_next(const char *s, uint32_t *cp);

/* ---- GSH icons (EA "SHPG" shape files) ------------------------------- */

typedef struct bbfont_image {
    int w, h;
    uint8_t *rgba;        /* w*h*4, owned */
    int gx_format;
} bbfont_image;

/* Decode the first image (top mip level) of a .gsh asset. */
bbfont_status bbfont_gsh_parse(bbfont_image *img, const uint8_t *data, size_t len);
void bbfont_image_free(bbfont_image *img);

/* ---- LOC string tables ------------------------------------------------ */

typedef struct bbfont_loc {
    uint8_t *buf;         /* whole file, owned */
    size_t len;
    uint32_t section_count; /* 4 in sku_us: keys, en-us, fr-us, es-us */
    uint32_t string_count;  /* strings per section (3344 in sku_us) */
} bbfont_loc;

bbfont_status bbfont_loc_load_mem(bbfont_loc *loc, const uint8_t *src, size_t len);
bbfont_status bbfont_loc_load_file(bbfont_loc *loc, const char *path);
void bbfont_loc_free(bbfont_loc *loc);

/* Map a language tag to a section index: "keys" 0, "en-us" 1, "fr-us" 2,
 * "es-us" 3 (sku_us/pqrs.loc ordering), or -1. */
int bbfont_loc_language_index(const char *lang);

/* Look up a key (case-sensitive, without the leading '$' used in screen
 * files) and write the string for `lang` as NUL-terminated UTF-8 into out
 * (truncated at a character boundary if it does not fit; returns
 * BBFONT_ERR_ARG with out holding the truncated text). The game's escapes
 * are left as stored: a literal backslash + 'n' for a line break and
 * "\\[BUTTON_A ]" for an inline icon (see GameGlyphs.gly). */
bbfont_status bbfont_loc_get(const bbfont_loc *loc, const char *key,
                             const char *lang, char *out, size_t out_size);

/* String `index` of `section` as UTF-8 (same truncation rules). */
bbfont_status bbfont_loc_get_index(const bbfont_loc *loc, uint32_t section,
                                   uint32_t index, char *out, size_t out_size);

#ifdef __cplusplus
}
#endif

#endif /* BBFONT_H */
