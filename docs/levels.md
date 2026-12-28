# Levels: files, format and loader

Step 5 of [the decomp plan](decomp-plan.md). It covers what is in `Levels.rpk`, the text
format every level file uses, how the game turns a level's layout grid into blocks, and
the loader functions. Addresses are for RBKE69 revision 0. **[V]** and **[I]** are used as
in [binary-map.md](binary-map.md).

Two scripts read the files. Extracting writes every asset in the archive, so it goes under
`build/`, which is not committed:

```sh
build/venv/bin/python tools/re/rpk.py list orig/extracted/files/Levels.rpk
build/venv/bin/python tools/re/rpk.py extract orig/extracted/files/Levels.rpk build/levels/raw
build/venv/bin/python tools/re/lvl.py schema $(find build/levels/raw -name '*.lvl')
build/venv/bin/python tools/re/lvl.py blocks build/levels/raw/.../SomeLevel.compressed.lvl
```

For what each part of a level file does in the game (rules, phases, medals, `ent`, the
other sections) and an example level, see the guide [level-format.md](level-format.md).

`rpk.py` follows the container described in [fonts.md](fonts.md). `lvl.py` parses the
text format and repeats the game's layout pass.

## What is in Levels.rpk [V]

The archive holds 521 assets. All are type `0x06FF` and all are zlib streams (names end
in `.compressed.<ext>`). Once inflated they are plain text.

| Extension | Count | Contents |
|---|---|---|
| `.lvl` | 381 | one level: block archetypes, then the level itself |
| `.stack` | 110 | a menu of levels (a campaign chapter, a multiplayer set), unlocks and rewards |
| `.lab` | 27 | a setting: sky, fog, lights, background props, music |
| `.header` | 1 | `all_level.header`: name, lab and description of every level, for menus |
| `.config` | 1 | `global.config`: game-wide tuning (bomb, firework, fragile and nuke explosions, audio, editor, graphics) |
| `.tools` | 1 | `!default.tools`: the 28 toys, from `Normal` to `Ghost Gun` |

`!default.tools` matters for the throw mod: the 13 throwing toys have a `throwing_params` group with the
ThrowParams fields from [throw-mod-design.md](throw-mod-design.md). The strength
thresholds are game data, not constants in code.

## Text format [V]

Every file uses the same format, checked by parsing all 521 files with `lvl.py`:

- Lines end in CRLF, except the first line, which starts with `#`, gives the source path
  and ends in a bare LF.
- A word alone on a line opens a group, and `end` closes it. Groups nest.
- `key = value` sets a field. A value is a quoted string, a number, `true`/`false`, or a
  comma-separated list (vectors and colors: `1.0, 2.0, 3.0`, `255, 255, 255, 254`).
- A quoted string may run over several lines; the layout layers do this. Backslashes are
  doubled inside strings (`\\` in `all_level.header` paths); `lvl.py` keeps them as written.
- Keys repeat, one entry per repeat. For example, a level has one `mii_data` group per
  Mii.

For example (made up, not from a shipped level):

```
def
  name = "Heavy"
  subtype = 0
  mass = 4.0
end
level
  layout
    default = "Heavy"
    a = "Heavy"
    layer = "
aaa
"
  end
end
```

How the game reads it:
- The reader is a bison grammar (`PQRS::Core::IO::yyparse` in allocation tags), with an
  expression type (`ExpressionProperty`, `OperatorExpression`).
- Typed listeners copy fields into objects; the
  `PQRS::Core::IO::GroupLoader::*PropertyListener` classes cover bool, int, float, color,
  Vec3, rotation, string, wide string and string hash.
- Field names are key objects built at startup by `Key::Key` ([blocks.md](blocks.md)).

`IO::OpenReader` (0x80038D84) inflates an asset (0x800382FC) and checks its first two
bytes (0x80039334, through 0x800392CC, which peeks and rewinds). If they are `HD`
(0x4844) it builds a `BinaryReader`; otherwise it builds a `TextReader`. So a binary form
of the same data exists. None of the shipped files use it. `LevelBuffer::LoadLevel`
(0x8001E7F0) builds a `BinaryReader` itself, without `OpenReader`, and then calls
`LevelData::LoadFile`, so
Create mode saves probably use the binary form (step 6) [I].

## A .lvl file [V]

Two functions read the top level of a `.lvl` the same way:
- `LevelData::LoadFileInto` (0x80113084) loads the first `level` into a `LevelData` the
  caller supplies. It has two routes in:
  - 0x80112D7C, called only from 0x800D2C2C. It opens the data through an IO resource
    object (vtable 0x80583AB0, whose load slot 0x801101FC inflates and does the `HD`
    check). Shipped levels probably come this way [I].
  - 0x80112DF8, called only from 0x801D0EFC. It opens the data itself (inflate, `HD`
    check, reader) and returns a byte checksum (0x80112FB8), which its caller compares.
    0x801D0EFC allocates `PQRS::Game::Data::LevelAssetHandler::LevelHeader` and
    `...::LevelData` objects, and the code around it formats `%016llu` names and
    mentions WiiConnect24 messages, so this is probably the path for levels received over
    WiiConnect24 or kept in NAND [I].
- `LevelData::LoadFile` (0x80112AC8) builds one `LevelData` (0x170 bytes) per `level`
  group and appends each to a list at file+0x20. Its only caller is
  `LevelBuffer::LoadLevel`, the binary path.

Each new file gets a fresh file object (0x801129F8): +0 points to a `LevelHeader` (0xD4 bytes,
constructor 0x80114C84), +4 the archetype map and +0x20 a list. So archetypes are per
file. Both
readers do the same thing with the groups:

- **Each `def` group** becomes a `BlockArchetype` (0x3C bytes) read by
  `PQRS::BlockArchetype::Load`. Its fields and flags are in [blocks.md](blocks.md). The
  `name` field is what the layout refers to.
- **The `level` group** becomes a `LevelData` (0x170 bytes), read by `LevelData::Load`
  (0x801121B0). It dispatches on each child group:

| Group | Handler | Notes |
|---|---|---|
| `game_level` | 0x801128AC, after the loop | one variant of the level's rules; see below |
| any other child | 0x80111C4C | `phase`, `level_setup_rule` and `award_medal_rule` directly under `level`, read only when the level has no `game_level`; `victory_movie` is always read (it only appears inside `game_level`) |
| `story_camera` | `CameraData` (0x70 bytes) | |
| `ent` | `BlockData` (0x80 bytes) via 0x80104554 | a single block placed by position, size and orientation |
| `layout` | 0x801133D0 | the block grid, below |
| `global_level` | 0x80111EB0 | `start_tool_id`, `float_height`, `world_offset`, Mii pen size, `initial_phase`, ... |
| `goal_volume` | 0x801117F8 | |
| `build_zone` | 0x80111680 | |
| `mii_data` | 0x801115C4 | one per Mii, with an optional `spawner` group |
| `prop` | `PropData` (0x80 bytes) | |
| `light` | `LightData` (0x40 bytes) | |
| `fog` | 0x8010E018 | |
| `color_wheel` | `ColorWheelData` (0x90 bytes), read by 0x80109A6C | |
| `ai_data` | 0x80111A28 | |
| `ent_pos` | `EntPosData` (0x30 bytes), read by 0x8010DE94 | a `position` and an optional `spawner` group |
| `spawn_max` | 0x80123F34 | |
| `level_preview` | 0x80111B20 | |

`lab` (in every level) and `desc` are not dispatched by `LevelData::Load`; something else
reads them, probably the menus through `all_level.header` [I].

**Rules: two forms [V].** 212 levels put `desc`, `phase` and the medal rules directly under
`level`; the other 169 wrap them in `game_level` groups, and no level has both.
- `LevelData::Load` first looks for a `game_level` child (0x80033894). It passes every
  child of `level` to 0x80111C4C, which reads `phase`, `level_setup_rule`,
  `award_medal_rule` and `victory_movie`. It skips the first three if a `game_level`
  exists (a bool from the group's IsGroup slot).
- After the loop, 0x801128AC picks one `game_level` group and runs 0x80111C4C on each of
  its children.
- `game_level` can repeat: 63 levels have two and 5 have three. The variant comes from the
  last word (+0xD0) of the file's `LevelHeader` (0x801129F0 returns it), counted from 0.
  With no Nth `game_level`, the code falls back to a `level` group nested inside `level`.
  No shipped level has one, so in practice no rules load.
- What sets the index is not traced. The data suggests the menus choose it: each
  `game_level` has its own `desc` with a unique `name`, and `.stack` files list levels by
  that name. Stacks name the second variant of 16 levels and the third of 4 [I]
  ([level-format.md](level-format.md)).

The archetype `name` values suggest what the subtypes from [blocks.md](blocks.md) are
[I]. These are frequent names for each subtype across all levels. 429 `def`s (263 of them
"Normal") have no `subtype` key; their subtype is 0, because the archetype constructor
0x8006A888 sets +0x14 to 0 [V].

| Subtype | Class | Common archetype names |
|---|---|---|
| 0 | `MobileBlock` | Normal, Points 10, Points -10 |
| 1 | `Block` | Immobile, Bulletproof Glass, Ore |
| 2 | `GoalBlock` | Goal Block, Gold Block |
| 3 | `MobileBlock` | used twice (score_ten, heavy_drop_block_01) |
| 4 | `VanishBlock` | Pop Away, Multihit Vanish, Ghost |
| 6 | `MobileBlock` | Glass, Shatter, Fragile |
| 7 | `MobileBlock` | Bomb; also bombless (12) |
| 8 | `MobileBlock` | Nuke Twin, Nuke; also Dragon (11) |
| 9 | `FloatBlock` | Float |
| 11 | `FireworkBlock` | Firework |

So bombs (7), nukes (8) and glass (6) are probably all `MobileBlock`s, set apart by code
that reads the subtype [I]. That fits `global.config`, which tunes `bomb`, `nuke`,
`fragile` and `firework` explosions by name.

## The layout grid [V]

`LevelData::LoadLayout` (0x801133D0) is how most blocks get into a level. The `layout`
group holds:

- **A legend.** Each single-letter key maps to an archetype name. Both cases of the letter
  map to the same archetype (the code inserts `tolower` and `toupper` of the key). An entry
  whose name is not an archetype of the file is dropped (0x801132A0, 0x801046A0), so its
  letter falls back to `default`.
- **`default`.** The archetype for a letter that has no legend entry. If it does not name
  an archetype either, the letter makes no block.
- **One `layer` string per layer.** Layers stack upwards: the first `layer` is y = 0.

Reading a layer:
- Leading whitespace is skipped, up to a second newline.
- Each line is a row (z), and each character a column (x).
- `.` and space are empty cells. `~` is empty too but still counts toward the grid's
  extent. CR is ignored.
- Any other character is stored in the cell, but only letters can make blocks: only a
  letter can have a legend entry or take `default`. Some levels draw with digits or
  symbols (`+ * / - @`), which produce nothing.
- The grid is a fixed 101 × 31 × 201 bytes (columns 0-100, layers 0-30, rows 0-200;
  0x80113DC0). Reads and writes outside it go to one scratch byte, which keeps the last
  value written, so a run could leak past the edge, or never end if that byte matches the
  run's letter. The largest shipped grids reach
  69 × 29 × 64 cells along each axis (from three different levels).

Making blocks:
- Cells are visited in x, then y, then z order. Each unvisited cell starts a block, and
  the code measures runs of the same character from the start cell only:
  1. along +x, the width;
  2. **for a capital letter only**, along +y, through the layers above: the height;
  3. along +z, the depth.
- Every cell of the box is cleared, and one `BlockData` (0x80 bytes) is made:
  - The record is a `BlockData`, which derives from `BlockArchetype` and gets a copy of
    the archetype's fields (0x8006A638; [blocks.md](blocks.md)).
  - `+0x40`: the centre. It is `(x + w/2 − X/2, y + h/2, z + d/2 − Z/2)`, where `X` and
    `Z` are the largest occupied column and row. One cell is one world unit.
  - `+0x60`: half the size, `(w, h, d) × 0.5`.
  - `+0x74`: a reference to the archetype.
- The pass also writes LevelData+0x140: x is 0.5 when `X` is odd and 0 when it is even, and
  z the same for `Z` (0x80113850-0x801138A0). This half-cell offset probably shifts the
  whole level so blocks sit on whole or half units [I].

So `aaa` in one row is one block three cells long, not three blocks. A capital `A` in the
same cell on three consecutive layers is one block three cells tall, while a lowercase `a`
gives three separate blocks.

Each `BlockData` is then added to the `LevelData` (0x8006A3D4) [I]. `Block::Spawn`
(0x8015EB78, [blocks.md](blocks.md)) takes a `BlockData` and makes the block object.

### Live check [V]

The test suite's "bomb" save state is in the level Bomb Push 2
(`campaign_modern/Bomb-BombBall_BombPush2`). `lvl.py blocks` gives it:
- 80 `Points 10` and 4 `Bomb`, which are 84 `MobileBlock`s;
- 6 `Immobile`, which are `Block`s.

Counting objects by vtable in that state gives exactly 84 `MobileBlock` and 6 `Block`
([blocks.md](blocks.md)). Treating each cell as a block, or ignoring capital letters,
gives other totals.

Across the 377 levels with a layout, the pass makes 28,738 blocks.

## Playing a changed level [V]

`rpk.py replace` writes a new `Levels.rpk` with assets swapped, and the game loads it.
To try a level:

```sh
# 1. Extract, then edit a copy of a level under build/.
build/venv/bin/python tools/re/rpk.py extract orig/extracted/files/Levels.rpk build/levels/raw
cp build/levels/raw/temp/REVOLUTION/Neutral/Levels/IO/levels/campaign_modern/Bomb-BombBall_BombPush2.compressed.lvl build/my.lvl
# 2. Rebuild the archive with the edited level in its place.
build/venv/bin/python tools/re/rpk.py replace orig/extracted/files/Levels.rpk \
    build/my/Levels.rpk BombPush2.compressed.lvl build/my.lvl
# 3. Make a copy of the disc folder and put the new archive in it
#    (on macOS, cp -cR makes a copy-on-write clone that costs no space).
cp -R orig/extracted build/mygame && cp build/my/Levels.rpk build/mygame/files/
# 4. Run the game on that folder.
GAME_DIR=$PWD/build/mygame tools/run.sh
# The test harness takes BOOMBLOX_TEST_GAME_DIR=$PWD/build/mygame instead.
```

NAME is the end of the asset's name as `rpk.py list` prints it; `/` may be used for `\`.
It must match exactly one asset: 9 level names (and 6 stack names) are also the end of
another's (for
example `Bluster.compressed.lvl`), so give the folder too
(`campaign_medieval/Bluster.compressed.lvl`).

What it took. The window, symlink and save-state points were found by testing; the others
are how the writer keeps to what the shipped archives do:
- **The game may decompress an archive in place** [I]. If the file sat exactly at the end
  of an output buffer of the unpacked size, every shipped `.rpk`'s writer would run 2 to
  26 bytes past its unread input (`rpk.in_place_margin` gives -2 to -26; it is never
  above 0). So either the buffer has some slack and the shipped streams sit close to it,
  or the data is not decoded in place. `replace` therefore makes
  the stream exactly the original's size, padding it by splitting runs of literals
  (and, when the new data compresses so much better that there are too few, storing the
  start of the data uncompressed), and keeps its margin no worse than the original's.
  The padding fallback is covered by `tests/unit` only; the levels played in the game
  never needed it. Fixing the margin alone did not stop the hang described next, so whether
  it matters is untested. A larger result is refused; it would need a new size in
  `sys/fst.bin`.
- **The game's RefPack decoder (0x802F4D54) keeps a 16 KiB window** [V: no shipped stream
  refers back further; rebuilt archives that did hung the game at boot, and the same
  content encoded within 16 KiB loads; the decoder stages output in a 0x4000-byte
  buffer]. The decoder is a streaming state machine that accepts
  `10FB`, `11FB`, `15FB` and `16FB` headers.
- **The layout is kept.** Every asset stays at its original offset, moved only by
  multiples of 0x20 after a changed asset, so alignments (textures and models sit on
  32-byte boundaries) and the original end padding survive. A rebuild that changes
  nothing unpacks byte for byte the same as the original, checked for `Levels.rpk` and
  `Shell.rpk`. Only `Levels.rpk` has been loaded in the game.
- **Symlinked sub-folders are not read.** A disc folder whose `files/`, `sys/` and other
  entries were symlinks gave "The disc could not be read" [V]. The runtime builds the
  file table with a recursive directory scan that does not follow directory links
  (`File::ScanDirectoryTree` in the vendored Dolphin code) [I]. The top folder itself
  may be a link. Use a real copy.
- **A save state holds the archive already unpacked**, so a test must cold boot. The
  test checkpoints are save states; use a fresh checkpoint folder.

Both routes start the same `moderngekko-run --game <folder>`. The harness route was
played through; `GAME_DIR` with `run.sh` was checked to boot on the copied folder.

Tested on Bomb Push 2 with its upper layers replaced by a pyramid of `Points 10` blocks
and a bomb. `lvl.py blocks` predicted 69 `MobileBlock` and 6 `Block`, and the running
level had exactly that. An earlier version without the table put every block below the
level's `ScoreHeightBelow` height of 3.0, and the game scored them all at once, as the
rule describes ([level-format.md](level-format.md)).

## Other files [V for the keys, I for the meaning]

- **`.stack`**: `id`, `name`, `stack_type`, `lab_theme`, `gameplay_type`, the level
  list, and unlock and reward groups (`unlock_level_rule`, `*_cookie` for characters,
  tools, stacks, movies, labs, props and blocks). They are read by `LevelStack::Load`
  (0x80110B40) into a `LevelStack` (0x128 bytes).
- **`.lab`**: `setup` (sky box, panel colors, camera and editor extents), `light`, `fog`,
  `prop` and `pathfinder_slot` (music and ambience).
- **`.header`**: one `level` group per level with `source_file_name`, `lab` and `desc`.
- **`.config`** and **`.tools`**: one `config_data` group and 28 `tool_data` groups.

## Not done yet

- **Where each file is opened.** The name-based loader (0x800388C0) has no direct callers;
  it is called through a pointer. The `.lvl` readers are reached from 0x800D2C2C
  (probably the shipped levels), 0x801D0EFC (probably WiiConnect24 or NAND levels) and
  `LevelBuffer::LoadLevel` (binary). Which code calls 0x800D2C2C (from 0x800D2B70 and
  0x800D2D84) for which level is not traced.
- **The fields of each section handler** beyond the key names, and the `LevelData` layout.
- **The binary (`HD`) form**, probably needed for Create mode saves (step 6).
- **A larger archive.** `replace` only writes archives that fit the original's size; a
  bigger level needs `sys/fst.bin` rewritten and a check of the game's buffer size.
- **Other archives in the game.** No-change rebuilds of `Shell.rpk` unpack identically,
  but only `Levels.rpk` has been loaded. An archive whose unpacked stream grows has only
  been played with an earlier version of the writer (16 bytes larger); the current
  writer's played archive was smaller unpacked.
- **Adding a level** rather than replacing one: the menus come from `.stack` files and
  the `.header`, which are not tested yet.
