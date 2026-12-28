# Fonts and localized strings

Notes on the Boom Blox (RBKE69) font and string files, written so a mod can
draw text in the game's own font. The decoder is
`mods/pullback-throw/bbfont.{h,c}` (C11, libc only); `tools/fonts/dump.c`
exercises it:

```sh
cc -std=c11 -O1 -Wall -Wextra -Imods/pullback-throw \
   tools/fonts/dump.c mods/pullback-throw/bbfont.c -o build/fonts/dump
build/fonts/dump orig/extracted/files/sku_us build/fonts
```

It writes atlases, icons and test renders to `build/fonts/`. That output comes
from the game's font assets, so it stays under `build/` and must never be committed.

[V] means checked against the files, the DOL or a screenshot. [I] means inferred.

## Files

| File | Contents |
|---|---|
| `sku_us/Font.rpk` (+ `Font.sqv` manifest) | 8 `.gsh` icons, 12 `.gfn` fonts, `GameGlyphs.gly` [V] |
| `sku_us/pqrs.loc` | every UI string: one key section, then en-us, fr-us, es-us [V] |
| `sku_us/en-us/` | `Bootup.rpk`, `LocTextures.rpk` and the attract movie. It holds no strings [V] |

## RPK container

- The whole file is one EA RefPack stream. The first two bytes are flags and
  `FB`: Font.rpk starts `15 FB`. With flag bit 0x80 or 0x04 set, the
  uncompressed size is 4 bytes big-endian; otherwise it is 3 bytes. Flag 0x01
  without 0x04 means a compressed-size field comes first and is skipped [V
  for `15 FB` and `10 FB`].
- Opcodes are the standard RefPack ones (2, 3 and 4 byte copies, `E0..FB`
  literal runs, `FC..FF` end) [V: Font.rpk unpacks to exactly the stated 805104 bytes].
- Once unpacked, everything is big-endian and made of chunks:
  `tag[4], u32 size` [V]. The size includes the 8-byte chunk header.
  - `STRM`: the size is the whole stream. Children follow at +8.
  - `AGRP`: one per manifest group (TGA, TTF, GLY). Its size covers its
    children, which follow inline at +8 [V].
  - `GHDR` (0x14 bytes): group header. It holds three u32s, e.g. `0x20,
    0x3AC, 0x20`. Their meaning is unknown and the decoder skips them [I].
  - `ASET` (0x28 bytes): `+08 hash, +0C type, +10 0, +14 0, +18 data offset,
    +1C data size, +20 name offset, +24 0`. The offsets are absolute in the
    unpacked stream [V]. The types are `0x7AD1` for gsh, `0x7BA6` for gfn and
    `0x6E39` for gly [V]. The hash algorithm is unknown.
  - `STRS`: the name strings, e.g. `.\temp\REVOLUTION\SKU_US\Font\Baveuse30.gfn` [V].
- Assets in Font.rpk are stored raw. Shell.rpk's `.compressed.screen` and
  `.compressed.tools` assets are zlib streams [V].

## GFN font ("FntG")

All fields are big-endian. Offsets are from the start of the asset.

| Offset | Type | Meaning |
|---|---|---|
| 0x00 | char[4] | `FntG` [V] |
| 0x04 | u32 | Varies (`404D0000`, `400F0100`, ...): version or flags, unknown [I] |
| 0x08 | u16 | 0x19E in every font, unknown |
| 0x0A | u16 | Glyph count: 159, or 155 for Baveuse48 [V] |
| 0x0C | u16 | 13 in every font, unknown |
| 0x0E | u16 | 9 in plain fonts, 13 in Outline fonts [V]. Meaning unknown |
| 0x10 | u32 | High byte: ascent (16 for Arial18, 31 for Baveuse30). The baseline is 1 to 2 px lower. Low byte: descent-like value [I] |
| 0x14 | u32 | Glyph table offset, always 0x80 [V] |
| 0x18 | u32 | Kerning table offset [V] |
| 0x1C | u32 | Texture: offset of an EA shape record (see below) [V] |
| 0x24 | u32 | Line height. In plain fonts it equals the tallest `y_offset+h` (Arial18 20, Baveuse30 41). Outline fonts store about twice that [V numbers, I meaning] |
| 0x2C | f32 | 1.0 |
| 0x30 | u32 | Offset of a 32-byte block header that comes before the texture record [V] |
| 0x34 | u32 | 0x7F, unknown |
| 0x38/0x3C | f32 | 1.0, 1.0 |
| 0x40/0x44 | f32 | 1/atlas_w, 1/atlas_h [V] |

**Glyph record** (16 bytes, sorted by code) [V: the decoded atlas and test renders line up]:

```
+0 u16 code (UCS-2)   +2 u8 w   +3 u8 h   +4 u16 atlas x   +6 u16 atlas y
+8 s16 x_offset       +10 u8 y_offset (top of bitmap below the line top)
+11 u8 kern count     +12 u16 kern first index   +14 s16 advance
```

**Kerning**: `u32 count`, then 4-byte entries `{u16 second, s8 amount, u8
first & 0xFF}`. Each glyph points at its own run of entries [V for the layout].
In the shipped fonts almost every entry is zero. Arial has only the `1 1`,
`f f` and `’ ’` pairs (-1 or -2 px), and Baveuse has no non-zero pairs at
all [V]. Kerning can be ignored in practice. The padding after the table
spells `Buy ERTS`.

**Texture** [V]: every font uses a 4-bit indexed atlas (GX **C4**, 8x8-pixel
tiles of 32 bytes) with a 16-entry **IA8** palette. The palette is white
(intensity 0xFF) with alpha going from 0x00 to 0xFF, so the atlas is a pure
coverage mask and colour is applied at draw time. Atlas sizes: Arial18
256x128; Arial18Outline, Arial24 and Baveuse18/24 256x256; Arial24Outline and
Baveuse24Outline/30/30Outline 512x256; Baveuse48 and Baveuse48Outline 512x512.

### EA shape records (shared with GSH)

The texture is a chain of EA "SSH-style" records [V]:

```
+0 u8 type  +1 u24 offset to next record (0 = last)  +4 u16 w  +6 u16 h
+8 u16 cx   +A u16 cy   +C u16 x/flags (0x2000)   +E u16 mip count << 12
+10 pixel data
```

- Image types: `0x18` is C4 and `0x19` is C8. The low nibble equals GXTexFmt
  [V for these two, I for the general rule].
- The palette record follows the image, at `image + next`. Its type is
  `0x30` in GFN (16x1) and `0x33` in GSH (256x1, of which only the first 0x200
  bytes are used). Both are IA8 TLUTs [V visually].
- Each image and palette is also preceded by a 32-byte block header:
  `u8 type, u24 (1 or 0x4001), u32 block size, u32 0x30, u32 data size, 0, 0,
  u32 w, u32 h`. A final `0x69` record carries the text `EAGL64` [V for the
  layout, I for the meaning].

### Fill and outline

- The game's font table at `0x8059FC90` lists 12 fonts [V, DOL]. Screen files
  refer to a font by its index in this table:

  | Index | Font |
  |---|---|
  | 0 to 3 | Baveuse18, 24, 30, 48 |
  | 4 | Arial18 |
  | 5 | Arial24 |
  | 6 to 9 | Baveuse18, 24, 30, 48 Outline |
  | 10 | Arial18Outline |
  | 11 | Arial24Outline |

  Each outline font sits at its plain font's index + 6.
- Screens (`Shell.rpk`, `*.compressed.screen`, zlib-compressed text) set
  `font = N` and `color = r, g, b` [V]:
  - The "HOW TO THROW" title (`Tutorial_ThrowTutorial`) is `font = 2`
    (Baveuse30) with colour 197, 54, 54.
  - The body lines are `font = 5` (Arial24) with colour 75, 81, 119.
  - "Good Job!" (`Tutorial_ThrowCongrats`) and the HUD centre texts in
    `Interface_Tutorial` are `font = 2`, with no colour set.
- In a gameplay screenshot (`build/shots/now.png`), the title is red Baveuse
  with a **white outline** behind it, and the Arial body text has no outline
  [V].
- The Outline fonts are separate, fatter coverage masks. Each glyph is 2*pad
  px wider and taller than its plain glyph, with the same advance: pad is 2
  for the 18 and 24 px fonts and 3 for 30 and 48 [V]. Drawing the outline
  font in white first and the plain font in the text colour on top
  reproduces the look [V: `build/fonts/render_Baveuse30.png`]. The code
  that layers them was not traced; that is the remaining [I].
- **Alignment**: the outline glyph's `y_offset` is not centred on the fill.
  Draw the outline font at pen + (-pad, -2*pad), i.e. (-3, -6) for
  Baveuse30/48 and (-2, -4) for Baveuse18/24 and Arial24. This was measured
  from alpha centroids over all glyphs, which give -3.06, -5.71 for Baveuse30 [V].
- Text appears at 1:1 in the game's 640x480 UI space. The screen rects for
  Baveuse30 titles are 30 to 50 px tall [V from the screen files, I for the
  scale].

## GSH icon ("SHPG")

`char[4] "SHPG"`, then `u32 file size` (**little-endian**), `u32 image count`
(big-endian, 1), `char[4] "A359"`, and an 8-byte directory entry per image
(`char[4] name`, `u32 offset`) [V]. The offset leads to an EA shape record as
above. All eight icons are 64x64 **C8** with a 256-entry IA8 palette and 6
mip levels; only the top level is decoded [V: `ui_wii_button_a-` decodes to
the grey round "A" button]. The file ends with a `0x70` record holding the
name (`UI_Infinity`).

`GameGlyphs.gly` is plain text, `KEY:Texture\0` pairs ending in `EOF`. For
example, `BUTTON_A:UI_Wii_Button_A-` maps the inline escape
`\\[BUTTON_A ]` in strings to an icon [V].

## LOC strings ("LOCH")

The whole file is **little-endian** [V]:

```
"LOCH", u32 header size (0x20), u32 0, u32 section count (4), u32 section offset[count]
section: "LOCL", u32 size, u32 0, u32 string count (3344),
         u32 string offset[count] (relative to the section), UTF-16LE NUL-terminated strings
```

- Section 0 holds the keys (ASCII in UTF-16), in no particular order, so
  lookup is a linear scan. Sections 1, 2 and 3 are en-us, fr-us and es-us,
  and string *i* in every section belongs to key *i* [V by content].
- Strings keep the game's escapes: a literal backslash followed by `n` is a
  line break, and `\\[BUTTON_A ]` is an inline icon [V]. In screen files a
  key is written with a leading `$`.
- Throw grades (en-us) [V]:

  | Key | Text |
  |---|---|
  | `TUTORIAL_LIGHT_THROW` | Light Throw! |
  | `TUTORIAL_MEDIUM_THROW` | Medium Throw! |
  | `TUTORIAL_HEAVY_THROW` | Strong Throw! |
  | `TUTORIAL_PERFECT_THROW` | Power Throw!! |

  Related strings: `TUTORIAL_GOOD_THROW` "Nice Throw!", `TUTORIAL_FAILED_THROW`
  "Failed Throw!", `TUTORIAL_GOOD_JOB` "Good Job!", `TUTORIAL_HOW_THROW`
  "HOW TO THROW", and `TUTORIAL_DESC_THROW_STRENGTH` "A light throw is good
  for nudging Blox. Try swinging harder!". No short standalone
  "Power"/"Strength" key exists.
