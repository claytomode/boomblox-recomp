# Level files: a guide to the `.lvl` format

A working guide to reading and writing a Boom Blox level file: what each part does in the
game, how sure we are, and what is still unknown. It builds on [levels.md](levels.md)
(files, loaders, the layout pass) and [blocks.md](blocks.md) (archetypes, flags,
properties). Addresses are for RBKE69 revision 0.

Every claim carries a tag, as in [binary-map.md](binary-map.md):
- **[V]** verified: read in the disassembly (the address is given), or shown directly by
  the data (for example, a key that always has the same type).
- **[I]** inferred: from names, from patterns across the 381 shipped levels, or from a
  plausible reading of code we have not fully traced. The basis is given.
- **unknown**: we cannot tell yet. These are collected at the end.

Counts such as "in 288 levels" come from `lvl.py schema` and small scripts over the
extracted files; they are [V] as statements about the data. No level content is copied
here. All examples are made up.

> **Changed levels can be played** with `rpk.py replace` ([levels.md](levels.md), "Playing a
> changed level"). The example level in section 8 was played in the game and behaved as
> described there. Most other claims here come from the code and the shipped levels, and
> are tagged as usual.

## 1. File skeleton

A `.lvl` file is the text format from [levels.md](levels.md): `key = value` lines, groups
opened by a bare word and closed by `end`, keys that may repeat.

```
#.\levels\Some\Path.lvl      first line: source path, ends in a bare LF
def                          zero or more block archetypes
  ...
end
level                        exactly one level group
  ...
end
```

**What the loader needs [V].** The reader walks the top-level groups: each `def` becomes a
`BlockArchetype`, and the first `level` becomes the `LevelData` (`LoadFileInto`
0x80113084; `LoadFile` 0x80112AC8, the binary path, builds one `LevelData` per `level` group). `LevelData::Load`
(0x801121B0) then dispatches each child of `level` by name. Nothing in that loop is
mandatory: a missing section is simply not loaded. Whether the game *runs* a level that
lacks, say, a camera or any rules is unknown.

**What every shipped level has [V, data].** All 381 have `level`, `level/global_level` and
`level/lab`. 377 have `def` groups and 377 have a `layout`, but not the same 377: 3 have neither, one
has `def`s but no layout, and one has a layout but no `def`s (so it makes no blocks). Every level
has at least one `phase` with a `camera`; in a few flat levels no phase has a
`tool_data` (9) or a `rule` group (13).

### Two forms of the rules: which one the game reads [V]

The rule groups (`phase`, `level_setup_rule`, `award_medal_rule`) and `desc` appear in one
of two places:

| Form | Levels | Layout |
|---|---|---|
| flat | 212 | `phase`, `desc`, `level_setup_rule`, `award_medal_rule` directly under `level` |
| wrapped | 169 | the same groups inside one or more `game_level` groups under `level` |

No level mixes the two. The game reads both, but never both at once:

1. `LevelData::Load` first asks whether `level` has a `game_level` child (0x80033894 at
   0x80112204).
2. It passes every child of `level` to 0x80111C4C. That function handles `phase`,
   `level_setup_rule` and `award_medal_rule` **only if there is no `game_level`**; with
   one, it accepts the group and drops it (the `r6` test at 0x80111C90, 0x80111D1C,
   0x80111DB0). It also handles `victory_movie`, with no such test.
3. After the loop, if a `game_level` exists, 0x801128AC picks **one** of them and runs
   0x80111C4C on its children, this time with the test off.

So a flat level uses its top-level rules, and a wrapped level uses exactly one
`game_level`. 63 wrapped levels have two `game_level` groups and 5 have three.

**Which `game_level` [V for the index, I for its source].** 0x801128AC takes the index
from the last word (+0xD0) of the file's `LevelHeader` (0x801129F0), counts `game_level`
groups from 0, and with no Nth group falls back to a `level` group nested in `level`
(no shipped level has one, so nothing loads). What sets +0xD0 is not
traced. The data suggests the menus pick it: each `game_level` has its own `desc` with a
unique `name`, and `.stack` files list levels by that `name`. Stacks name the first
variant of 135 levels, the second of 16 and the third of 4 [V, data]. So a stack entry
probably selects both the file and the variant [I]. The variants usually differ in
`desc/game_style` and `level_setup_rule` (player counts, co-op).

**`desc` is not read by `LevelData::Load` [V].** Neither the dispatch loop nor
0x80111C4C looks for it. `desc` keys are read by code near 0x80115A6C-0x80115C7C, which
is not called from that loader, and `all_level.header` repeats every level's `desc`. So
`desc` is for the menus [I], but its `name` must still be there and unique, because
stacks find levels by it (above).

## 2. Block archetypes (`def`)

Each `def` defines one kind of block. The layout and `ent` groups refer to it by `name`.
Archetypes are per file: the layout can only use the file's own `def`s ([levels.md](levels.md)).
Fields, flags and properties are listed in [blocks.md](blocks.md); this is the practical
summary.

**Defaults [V, archetype constructor 0x8006A888].** A field that is absent keeps:

| Field | Default |
|---|---|
| `mass` | 1.0 |
| `friction` | 0.5 |
| `restitution` | 0.2 |
| `subtype` | 0 (a plain `MobileBlock`) |
| `group` | -1 |
| `color` | 8 |
| flags | all clear |
| numeric properties (`score`, `vanish_hits`, ...) | not set (the map starts empty) |

**What the shipped files use [V, data].** Per file, `name` and `subtype` appear in all
377 files with defs, but 429 individual `def`s leave `subtype` out (so 0). Common keys,
by number of files: `score` 338, `vanish_hits` 263, `transparent` 245, `impact_vfx_hash`
199, `group` 137, `mass` 122, `dont_show_score` 102, `friction` 80, `color` 76, `spawner`
64, `touchable_index` 56, `owner_locked` 36. Rare: `skinny`, `grab_through`, `immobile`,
`switch_rock_to_gold`, `fortification_type`, `shatters`, `restitution`, the three
`constrain_*`, `use_havok_sphere`, `bomb_strength`.

**Subtype picks the class [V], the name hints the behaviour [I].** See the subtype table
in [levels.md](levels.md): 0 normal, 1 immobile (`Block`), 2 goal (`GoalBlock`), 4
vanish, 6 glass, 7 bomb, 8 nuke, 9 float, 11 firework.

**`group` is a bit mask [I].** Values in `def`s are 0 or single bits (low bits, 1<<17 to 1<<19, 1<<25 to 1<<30) [V,
data]. Rules filter blocks by a `group` mask (section 5), so a group
bit tags blocks that a rule watches, such as one player's fort.

**`spawner`** turns the archetype into a spawner (it emits blocks, Miis or projectiles).
Its sub-groups (`spawner_driver`, `spawner_object`, `spawner_targeter`, `spawner_actor`)
are shallow here; see section 6.

## 3. The layout

The `layout` group is how almost all blocks get into a level. The full rules, checked
against a live level, are in [levels.md](levels.md) [V]. In short:

- **Legend.** One-letter keys map a letter to a `def` name: `a = "Plain"`. Upper and lower
  case of a letter share one entry. A name that is not a `def` in this file is dropped.
- **`default`.** The archetype for any letter with no legend entry. If it names no `def`,
  such letters make nothing.
- **Layers.** Each `layer = "..."` string is one horizontal slice. The first is y = 0, the
  next y = 1, and so on upwards. Inside a layer, each line is a row (z, increasing down
  the page) and each character a column (x, increasing to the right).
- **Empty cells.** `.` and space are empty. `~` is empty but still counts toward the
  grid's size (useful to pad the centring). Only letters make blocks; digits and symbols
  make nothing.
- **Runs merge.** Each block starts at its first cell in x, y, z order, then grows along
  +x while the letter repeats (width), **along +y only for a capital letter** (height,
  through the layers above), and along +z (depth). The whole box is cleared, so the cells
  it covers make no more blocks. `aaa` on one row is one block 3 long; `A` in the same
  cell on three layers is one block 3 tall; `a` there is three blocks.
- **Units and centring.** One cell is one world unit. A block's centre is
  `(x + w/2 − X/2, y + h/2, z + d/2 − Z/2)`, where X and Z are the largest occupied
  column and row. So the grid is centred on x and z, and y = 0 is the floor. The record
  stores half the size, `(w, h, d) × 0.5`. When X (or Z) is odd, a level-wide offset of
  0.5 is stored too (LevelData+0x140).
- **Limits.** The grid is 101 columns × 31 layers × 201 rows. Cells outside it go to one
  scratch byte, which can make runs misbehave, so stay inside.

**Example (made up).** Two archetypes, `Plain` (subtype 0) and `Goal` (subtype 2):

```
layout
  default = "Plain"
  a = "Plain"
  g = "Goal"
  layer = "
aa.G
aa..
"
  layer = "
...G
"
end
```

Here X = 3 and Z = 1. The pass makes two blocks (checked with `lvl.py blocks`):

| Block | Start cell | Size (w, h, d) | Centre | Why |
|---|---|---|---|---|
| `Plain` | (0, 0, 0) | 2, 1, 2 | (−0.5, 0.5, 0.5) | `aa` runs 2 in x and 2 in z; lowercase, so no height |
| `Goal` | (3, 0, 0) | 1, 2, 1 | (2, 1, 0) | capital `G` on layers 0 and 1 |

The four `a` cells become one 2 × 1 × 2 block, not four cubes. Because both X and Z are
odd, the level offset is (0.5, 0, 0.5).

Note that the depth run is measured from the start cell alone. A shape that is not a box
(an L, say) can produce a box that swallows cells of another letter; draw such shapes
with different letters or separate runs.

## 4. `ent`: single placed blocks

`ent` places one block by coordinates instead of the grid. It appears under `level` in 4
files (several per file), under `level_preview` in 14, and inside spawners, where it is
the object spawned [V, data].

What the loader does (0x80104554) [V]:
1. If the group has a `name`, the archetype of that name is looked up and its fields are
   copied into the record (0x8006A638), as the layout does.
2. The same group is then read by `BlockArchetype::Load` (0x801040BC, called at 0x80104628). So an `ent` can
   carry any archetype key itself (`subtype`, `mass`, `score`, flags, ...), and these
   override the named archetype.
3. `position` → +0x40 (Vec3), `orientation` → +0x50 (a rotation listener), `size` →
   +0x60 (Vec3).

What the values mean:
- `position` is the block centre in world units, the same field the layout fills [V].
- `size` is **half** the extent: it is the field the layout fills with `(w, h, d) × 0.5`
  [V], and a unit cube is written `0.5, 0.5, 0.5` (the most common value by far) [V, data].
- `orientation` is three angles in **degrees** [I]: values are near 0, ±90 and so on. The
  axis order is unknown.
- `type` is 2 in nearly every `ent` [V, data]. 2 is the block bit of the entity type mask
  (section 5) [I]. Where `BlockArchetype::Load` stores `type` is not mapped.
- Shipped `ent`s under `level` have no `name`, so their fields come from the group alone.

## 5. Rules and phases

This is how a level decides scoring, winning, losing and medals.

### Structure

```
game_level                 (or these groups directly under level; see section 1)
  desc                     menu text, not read by LevelData::Load
  level_setup_rule         one or more: player counts, turns, special modes
  phase                    one or more
    camera                 start camera
    tool_data              one or more: toys for this phase
    countdown_timer = true (optional)
    rule                   general rules
    impact_rule            rules that react to collisions
    goal_volume_rule       rules that react to goal volumes
    goal_volume_touch_rule
    activate_rule
    phase_setup_rule
    phase_setup_ai_rule
  award_medal_rule         usually three: one per medal
  victory_movie            optional
```

**How a rule is built [V].** Every rule group has a `rule_id` string. The phase dispatcher
(0x80119F00) sends each group to a handler (0x8011A9AC-0x8011AD30; six handlers for the
seven group names, `phase_setup_rule` and `phase_setup_ai_rule` sharing 0x8011AA60), which looks the `rule_id` up in one
registry (0x80121148) and, if found, creates a `RuleData`, loads it from the group
(vtable slot +0x14) and adds it to a per-group list in the `PhaseData`. An unknown
`rule_id` is skipped (the null test at 0x8011AA04) [V]. The registry is filled at
startup (0x801BB2F8): 49 names, each with a factory. 32 of them are used by the shipped
levels.

The group name only picks the list; the registry is shared [V]. Lists in `PhaseData`:
`rule` +0x08, `phase_setup_rule` and `phase_setup_ai_rule` +0x18, `activate_rule` +0x28,
`impact_rule` +0x38, `goal_volume_rule` +0x48, `goal_volume_touch_rule` +0x58. Presumably
each list hears different events (impacts, goal volumes, ...), so a `rule_id` should go
in the group it is used with in the shipped levels [I].

### What a phase is [I]

A phase is a stage of a level with its own camera, toys and rules. 200 flat levels and
213 `game_level`s have one phase; 12 flat levels and 29 `game_level`s have two (mostly the
`GoldDigging` and `GoldBlasting` styles) [V, data]. `global_level` has an `initial_phase` key that the
loader reads (0x80112120), but no shipped level sets it. How the game moves from one
phase to the next is **unknown**: in two-phase levels, the first phase's ending rules use
result bits 0x100 and 0x200 (below), never 0x400.

### Fields every rule has [V]

The base `RuleData` (constructor 0x8011CA64, loader 0x8011CB30) reads these keys for
every rule, whatever its `rule_id`:

| Key | Offset | Type | Default | Meaning |
|---|---|---|---|---|
| `rule_id` | +0x08 | string | | which rule class |
| `result` | +0x18 | int | 1 | what happens when the rule fires: bit flags, below |
| `score` | +0x1C | int | 0 | a score value [I] |
| `score_multiplier` | +0x20 | float | 1.0 | scales awarded score [I] |
| `result_set`, `result_clear` | +0x28, +0x2C | int | 0 | flags set or cleared on firing [I] |
| `result_global_set`, `result_global_clear` | +0x30, +0x34 | int | 0 | the same, for global flags [I] |
| `tool_depend` | +0x38 | int | 0 | unknown |
| `message_to`, `message_id` | +0x3C, +0x40 | int | 0 | rule messages (not used in shipped levels) |
| `delay_result` | +0x44 | float | 1.0 | delay before the result applies, probably seconds [I] |
| `reset_on_phase`, `reset_on_turn`, `reset_on_round` | +0x48-+0x4A | bool | false | reset the rule's state at that event [I] |
| `disabled` | +0x4B | bool | false | [I] by name |
| `always_enabled` | +0x4C | bool | false | [I] by name |

The base also gives each rule a unique id from a global counter (+0x24).

### The `result` bit flags

`result` is a bit mask [V: 0x800ED33C tests it bit by bit]. The function that applies a
result is at 0x800ED33C (`r4` = the result, `r5` = an object whose +4 refers to the rule
data, `r6` = the entity involved, if any). It sits next to the `$RESULT_YOU_WIN` and
`$RESULT_NICE_TRY` code, so it probably belongs to the referee [I]. It tests the bits as
follows:

| Bit | Value | What the code does | Meaning |
|---|---|---|---|
| 1 | 0x2 | 0x800ECB78: sets the referee's +0x109 flag, clears +0x10A | **success** [I, strong: +0x109 later plays the crowd "cheer" (0x800EC7F0)] |
| 2 | 0x4 | 0x800ECC40: sets +0x10A, clears +0x109 | **failure** [I: the opposite of 0x2] |
| 3 | 0x8 | passed to the two calls above as a modifier | **tentative**: see below [V for the logic] |
| 9 | 0x200 | 0x800EFA08, which is 0x800ECB78 with the modifier on | **tentative success** [V that it is 0x2 with the 0x8 modifier] |
| 4 | 0x10 | 0x800EDEEC(entity): takes the entity's position and calls its vtable +0x74 | acts on the entity; probably removes or breaks it [I] |
| 5 | 0x20 | 0x80068914(entity, 1): sets byte +0x20 of the entity | unknown |
| 6, 14-18 | 0x40, 0x4000, 0x8000, 0x10000, 0x20000, 0x40000 | the score path (mask 0x7C040): with an entity, calls its vtable +0x3C (`Block::GetScore`, named by its allocation tags) and scales by a factor from the rule; without one, uses a value from the rule data (0x800F322C) | **award score** [I]; 0x40000 inverts the flag passed to `GetScore` [V], meaning unknown |
| 8 | 0x100 | 0x800EF9A0(current player) | end of turn [I]; in turn-based play player 5 sets a flag instead |
| 10 | 0x400 | 0x800EF92C: in turn-based play 0x800EEC18; otherwise notifies all rules, shows the "player turn" message (`$SHELL_PLAYER_TURN_FORMAT`, 0x800EECF0) and starts a new round | next player or next turn [I] |
| 23 | 0x800000 | 0x800EF44C: increments the round counters (+0x48, +0x4C) and notifies every rule | **new round** [V for the counters] |
| 19-22 | 0x80000, 0x100000, 0x200000, 0x400000 | 0x800EE270(index 0-3): sets byte +0x60+index once, then 0x800EF5FC | a per-player or per-team event, players 1-4 [I]; used only by `GroupTargetEntCountEquals` |
| 0 | 0x1 | not tested here | unknown; used by `TargetEntCountStat*`, `GoalVolumeEnter`, `GoalVolumeExit`, `Tutorial`, `ShuffleboardImpact`, and it is the default |

**Tentative vs final [V, 0x800ECB78 and 0x800ECC40].** The referee keeps three flags:
success (+0x109), failure (+0x10A) and final (+0x10B).
- Success without 0x8: ignored if a final failure is already set; otherwise success, final.
- Success with 0x8 (or 0x200): taken only if nothing is decided yet; not final.
- Failure without 0x8: always taken; failure, final.
- Failure with 0x8: taken unless the outcome is already final; not final.

So a final failure beats everything, and a tentative result can be overruled. In
practice: clearing all scoring blocks gives 0x200 (the level ends well, and the medal
depends on the score), while running out of throws gives 0x4, or 0x4|0x8 when a success
may still come in.

**Common values [V, data]:** 0x50 (score + 0x10) on most impact and height rules; 0x40
(score only); 0x200 on "all targets gone" and timer rules; 0x2 on `HeightBelow`; 0x4 on
throw and timer limits.

### Entity filters: `type`, `subtype`, `group`

Most rules watch some entities. They name them with three masks:

- **`type` is an entity-class bit mask [V].** Each entity class stores its bit at +0x08
  in its constructor, and the impact rule builds a filter from an entity by reading
  +0x08 (0x800F4D04). The bits:

| Bit | Class | Where it is set |
|---|---|---|
| 0x1 | `SafetyNet` | 0x80100900 |
| 0x2 | `Block` | 0x8015ED30 |
| 0x4 | `Mii` | 0x800E28E8 |
| 0x8 | `Projectile` [I] | 0x800E8690, next to the `Projectile` constructor |
| 0x10 | `Prop` | 0x800E9728 |
| 0x20 | a class built on the entity base near the beam-tool code [I] | 0x8014D6B8 |
| 0x40 | `Ragdoll` | 0x80149EDC |
| 0x80 | `EntPos` | 0x800FF95C |
| 0x200 | unknown class | 0x800CCEE8 |
| 0x800, 0x1000, 0x2000, 0x4000, 0x8000, 0x20000 | editor objects (`EditorBlock`, `EditorProp`, `SetEnt`, `EditorGoalVolume`, `EditorMii` 0x80090248, `EditorEntPos` 0x8008DB4C) | |

  Levels use 2 (blocks) and 4 (Miis) for the watched entity, and 1, 8, 16, 32 and 17 for
  the other side of an impact (`typeB`).

- **How a filter matches [V, 0x800F4C58].** A rule's (`type`, `subtype`, `group`) is
  compared with the entity's: the `type` masks must share a bit; `subtype` and `group`
  match when either side is 0 or the masks share a bit. The entity side is built at
  0x800F4D04 from its type (+0x08), its vtable +0x4C (subtype) and vtable +0x1C (group).
  Single filters are tested by 0x800F4BE4 (called from the per-entity rule loop at
  0x800EFB6C); impact rules by 0x800F4E34 (via 0x800F4D8C from 0x800EB3FC), which
  matches both entities' triples.
- **`subtype` is a mask over subtypes [V for blocks].** A block answers `1 << subtype`
  (vtable +0x4C, 0x801A0374), so for blocks (type 2) bit *n* means archetype subtype *n*: 0x1 normal, 0x4 goal, 0x10 vanish, 0x40 glass, 0x80 bomb, 0x100
  nuke; 0xFFFF or 0x7FFFFFFF means any, and 0x7FD (2045) means every subtype except 1
  (immobile). For Miis (type 4), `mii_data/subtype` is already a single bit (every value
  in the levels is a power of two) and the rule mask is matched against it. That Mii subtypes
  are bits is [I, data].
- **`group` is a mask over archetype `group` bits.** 0 on either side matches anything [V];
  that the entity side is the archetype's `group` is [I].

The filter object (constructor 0x8011CFFC, loader 0x80121680) holds `type` (default 2),
`subtype`, `group` and `compare_type` [V]. The impact rule has two such triples: `type`,
`subtype`, `group` for one entity and `typeB`, `subtypeB`, `groupB` for the other
(0x8011E8F4) [V].

### `compare_type` [V, 0x800DD02C]

One comparison enum, called directly by the medal evaluator (0x800DCFE4), `AwardMedal`
(0x800F8854), the `TargetScore`/`TargetToolUsedCount` rule (0x800F7B48) and 0x800DE0F4. It compares a
measured value with a target (`target_count`):

| Value | Test |
|---|---|
| 1 | value < target |
| 2 | value ≤ target |
| 3 | value > target |
| 4 | value ≥ target |
| 5 | value = target |
| 6 | value ≠ target |
| other | never true |

For the `TargetEntCount` family, the name sets it (0x8011D990): `...Equals` → 5,
`...GreaterThan` → 3, `...LessThan` → 1 [V]. `HeightBelow` sets 2 and `HeightAbove` 4
(0x8011D0B4) [V], written into the filter's `compare_type` slot (+0x64 of a filter at
+0x50), so it is the same field [V]. These defaults are applied when the `rule_id` key is
read. `TargetToolUsedCount` keeps its comparison at +0x50 (0x800F7B48 passes it to 0x800DD02C),
and neither its constructor (0x8011E160) nor the base one (0x8011CA64) writes +0x50. So
without `compare_type` the value is whatever the allocator left: 0, which never matches,
if the heap is zeroed [I]. 24 shipped ones omit `compare_type`.

### Rule types used in the shipped levels

32 `rule_id` values appear (count of rule groups, then of files) [V, data]. Parameter
meanings are [I] unless marked.

| `rule_id` | Group | Uses | Files | What it does, and its parameters |
|---|---|---|---|---|
| `Impact` | impact_rule | 1647 | 288 | fires when an entity matching `type`/`subtype`/`group` collides with one matching `typeB`/`subtypeB`/`groupB` [V for the fields]. Nearly every level has two `always_enabled` defaults: vanish blocks hit by a projectile (0x40) and glass blocks hitting the safety net (0x50) |
| `AwardMedal` | award_medal_rule | 1066 | 313 | one medal threshold; see below |
| `ScoreHeightBelow` | rule | 491 | 227 | score matching blocks that fall below `target_height` |
| `GoalVolumeEnter` | goal_volume_rule | 343 | 125 | a matching entity enters a goal volume of `goal_volume_type`; `score_multiplier` |
| `TargetEntCountEquals` | rule | 265 | 168 | the number of matching entities equals `target_count` (5) |
| `TargetToolUsedCount` | rule | 205 | 119 | throws used, compared with `target_count` by `compare_type` (data: 5 in 178, 1 in 3, absent in 24); `target_player`, `is_primary_metric`, `wants_interface_display` |
| `PositiveScoreableTargetEntCountEquals` | rule | 200 | 130 | matching blocks with positive score left = `target_count` (usually 0 → 0x200) |
| `MultiplayerSetup` | level_setup_rule | 190 | 168 | `min_players`, `max_players`, `coop`, `turns`, `split_screen`, `turn_switch_time_seconds`, `num_players` |
| `TimerCountDown` | rule | 121 | 104 | a timer of `target_time` seconds; fires at the end (0x200 or 0x4) |
| `TargetEntCountLessThan` | rule | 120 | 90 | count < `target_count` (1) |
| `TargetEntCountStatAttack` / `...StatDefend` | rule | 96 / 79 | 83 / 72 | counts for the results screen; `is_primary_metric`; result 0x1 |
| `HeightBelow` | rule | 80 | 68 | a matching block (data: the goal block) is at or below `target_height` → 0x2 |
| `Dependent` | rule | 67 | 49 | fires when the flags in `required_set` are set by other rules (`result_set`, `result_clear`) |
| `PhaseSetupAi` | phase_setup_ai_rule | 64 | 38 | sends `message` to the AI at phase start |
| `GoalVolumeExit` | goal_volume_rule | 58 | 24 | a matching entity leaves a goal volume |
| `SpawnerTargetEntCountEquals` | rule | 50 | 42 | count of spawned matching entities = `target_count` |
| `GroupTargetEntCountEquals` | rule | 48 | 16 | count of a `group` = `target_count`; results 0x80000-0x400000 |
| `PhaseSetupText` | phase_setup_rule | 46 | 12 | shows `phase_title` at phase start |
| `GoalVolumeTouch` | goal_volume_touch_rule | 40 | 10 | `timer_seconds`, `check_on_end_turn`; result 0x40000 or 0x50 |
| `PlayerReadyPhaseControls` | rule | 23 | 23 | |
| `PositiveScoreableTargetEntCountLessThan` | rule | 15 | 15 | |
| `HeightBelowCountGreaterThanOrEqual` | rule | 12 | 12 | at least `target_count` matching blocks below `target_height` |
| `Fortification` | level_setup_rule | 11 | 11 | build-then-attack mode; `attack_only`, `fortification_attack_camera`, `fortification_build_camera` |
| `Highlander` | rule | 10 | 5 | |
| `ScoreableTargetEntCountLessThan` | rule | 8 | 8 | |
| `Activate` | activate_rule | 7 | 7 | result 0x4000 |
| `TutorialSetup` / `Tutorial` | level_setup_rule / rule | 7 / 7 | 7 / 7 | `tutorial_action` |
| `PlayerTurnCamera` | rule | 5 | 5 | `player_turn_camera` groups |
| `TargetScore` | rule | 5 | 5 | score compared with `target_count` |
| `ShuffleboardImpact` | impact_rule | 5 | 5 | a variant of `Impact` |

Registered but unused: `HeightAbove`, `ScoreHeightAbove`, `TargetEntCountGreaterThan`,
`ScoreableTargetEntCountEquals`, `ScoreableTargetEntCountGreaterThan`,
`PositiveScoreableTargetEntCountGreaterThan`, `SpawnerTargetEntCountLessThan`,
`SpawnerTargetEntCountGreaterThan`, `LevelRoundCount`, `PhaseRoundCount`, `WhoWonByScore`, `ScoreEnts`,
`IncomingMessage`, `BanditActivateBomb`, and the stack-file rules `UnlockLevel`,
`UnlockCookie`, `ProgressCookie`.

### Medals: `award_medal_rule` [V, 0x8011EC18 and 0x800DCEA4]

`AwardMedal` reads `achievement` (+0x50, default 6), `medal_metric` (+0x54, default 6),
`medal_alert` (+0x70, default 0), `target_count` (+0x74, default -1), and a filter
(`type`, `subtype`, `group`, `compare_type`) at +0x58. Its loader (0x8011EC88) calls the
common loader first, so `result` is read too; no shipped `AwardMedal` sets it.

At the end, 0x800DCEA4 works out the medal: for medal level 0, then 1, then 2, it looks
for an `AwardMedal` whose `achievement` is that level and whose metric passes
`compare_type` against `target_count`. The first level that passes is the medal; if none
does, the answer is 3 (no medal).

- **`achievement`**: 0, 1, 2, checked best first, so 0 = gold, 1 = silver, 2 = bronze
  [I: Boom Blox has three medals, and the shipped levels have about one rule per
  achievement value: 360, 353, 353].
- **`medal_metric`** picks the measured value:

| Value | Read from | Meaning [I] | Used with (data) |
|---|---|---|---|
| 0 | referee +0x40 | time (left) | `compare_type` 4, timed styles |
| 1 | per player (0x800EE108), summed in co-op | throws used [V in the game, section 8] | `compare_type` 2, topple styles |
| 2 or other | per player (0x800EE644), summed in co-op | score | `compare_type` 4, points styles |
| 3 | referee +0x48, the round counter | rounds [V for the counter] | not used |
| 4 | 0x800EFFA8, given the filter (it builds a `TargetEntCount` rule from it) | count of matching entities | `compare_type` 4 in 219 of 220; all 220 set `type`/`subtype` |

- **`medal_alert`**: values 1-6 in the data; meaning unknown (probably a UI cue).

`desc` has `metric` and `compare_type` too (19 levels), for the menus [I].

## 6. Other sections (shallow)

Key names are [V] (the loader reads them, or the data shows them). Meanings are [I] from
names unless marked.

| Section | Files | Keys and notes |
|---|---|---|
| `global_level` | 381 | read by 0x80111EB0: `float_height`, `start_tool_id`, `disable_rules`, `mii_pen_width`, `mii_pen_length`, `mii_pen_x_offset`, `mii_pen_z_offset`, `viewports`, `cheerleader_scale`, `score_audio_threshold`, `score_audio_increment`, `goal_volume_center_ref`, `initial_phase`, `world_offset` [V] |
| `lab` | 381 | `lab_id`, `name`, `lab_theme`, `start_music`: the setting (sky, lights, music) from a `.lab` file. Not dispatched by `LevelData::Load` [V]; the header repeats it |
| `goal_volume` | 134 | `position`, `dimensions`, `goal_volume_type`, `color`, `goal_multiplier_texture`, `owner`. `goal_volume_type` links it to `goal_volume_rule`s with the same value |
| `build_zone` | 17 | `build_zone_type`, `position_x`, `position_z`, `dimension_x`, `dimension_z`, `color`, `is_exclusive`: where players may build |
| `mii_data` | 347 | one Mii each: `position`, `subtype` (one bit, section 5), `group`, `score`, `character_strength`, `wander_radius`, model and sound ids, `cheerleader`, `hates_player`, optional `spawner` (a Mii that throws) |
| `prop` | 33 | `model`, `position`, `orientation`, `mass`, `friction`, `restitution`, `fixed`, `collision`, `cast_shadows`, optional `spawner` |
| `light` | 1 | `type`, `position`, `direction`, `color`, `lightset`, `cast_shadows` |
| `fog` | 0 | handler 0x8010E018; not used in any `.lvl` |
| `color_wheel` | 24 | the color-wheel toy's wheel: position, speeds, `faces`, hide rectangle |
| `ai_data` | 187 | `character_class`, `ent_target_type_N`, `ent_target_subtype_N`, `ent_target_action_N`, `ent_target_sequence_N` (N = 1-3), speeds, `targeter_id`: what a computer player aims at, presumably with the same type and subtype masks |
| `ent_pos` | 59 | a `position` plus a `spawner`: a point that spawns things (in the data, Miis) |
| `story_camera` | 180 | `position`, `look_at`, `look_at_enabled`, `move_time_seconds`, `hold_time_seconds`: the intro fly-by, one group per shot |
| `spawn_max` | 66 | caps: `max_blocks`, `max_miis`, `spawn_mii_subtype_max` (`subtype`, `max`) |
| `level_preview` | 14 | `ent` groups: blocks shown in the menu preview |
| `desc` | all | `name` (a `$`-string key), `description`, `game_style`, `difficulty`, optional `metric`, `compare_type`, `indicate_cookie`, `is_bonus`, `unlock_description`, `wii_id` |

**Spawners.** A `spawner` has four parts: `spawner_driver` (`spawn_driver_type`,
`spawn_rate`, `spawn_intial_delay` — sic, `spawn_max_objects`,
`spawn_num_objects_then_stop`, ...), `spawner_object` (`spawn_object_type` and an `ent`,
a `mii_data` or projectile settings), `spawner_targeter` (`spawn_targeter_type`, `spawn_yaw`,
`spawn_pitch`, `spawn_force`, `spawn_accuracy`, ...) and `spawner_actor` (the visible
emitter). The enum values are unknown.

**`game_style` values [V, data].** 29 values occur:
`TopplePositivePoints` 58, `Topple` 52, `Dismantle` 45, `ShootingGallery` 33,
`MPTopplePositivePoints` 30, `GoldDigging` 24, `NumbersGame` 21, `Ripoff` 18,
`TimedProtectKitten` 18, `DismantleSaveMii` 15, `SweepLooseHand` 14,
`TimedLeadTheGorillaToGoal` 13, `ShootingGalleryPoints` 12, `GoldBlasting` 12,
`ProtectKitten` 12, `BridgeCrossing` 12, `ZombieAttack` 10, `Shell` 9, `Fortification` 8,
`Domination` 8, `ProtectSheep` 6, `CoopTopple` 5, `Shuffle` 5, `EmptyLevel` 4,
`Bombardment` 3, `TrickshotAll` 3, `DestroyThrowsHeight` 2, `DestroyThrowsScore` 1,
`SweepHose` 1. The code compares the style by string in places: for example 0x8011583C
tests for `GoldBlasting` or `GoldDigging` [V]. What each style changes beyond the rules is
mostly unknown; the names suggest the game type shown to the player (topple a goal
block, clear point blocks, protect characters, and so on) [I]. The rules, not the style,
decide winning and losing [I].

## 7. How a level connects to the rest [I unless marked]

- **Stacks.** A `.stack` file lists levels by `desc/name` (repeated `name` keys after the
  stack's own), and also nests other stacks by their names. Every level name in a stack
  matches a level or `game_level` `desc/name` in `all_level.header` [V, data].
- **Header.** `all_level.header` has one `level` per file: `source_file_name`, `lab`, and
  either `desc` (plus `level_setup_rule`) or the `game_level` groups with their `desc` and
  `level_setup_rule`. The menus can list levels and player counts without opening every
  file.
- **Lab.** `lab/lab_id` and `lab/name` pick the setting.

So a new level would need a header entry and a stack entry, not only a `.lvl` file.

## 8. Writing a level (tested in the game)

This is a minimal level put together from the verified pieces above. It aims for: two
block kinds on the grid, one phase, a win when the goal block falls low enough, and a loss
when the throws run out. It has been played in the game, in place of Bomb Push 2 ([levels.md](levels.md), "Playing a changed level"),
with `lab/name` copied from that level (`"$TYPE_LAB_GENERIC_NIGHT"`). What happened [V]:
- It loaded with 3 `MobileBlock`s and 1 `GoalBlock`, as `lvl.py blocks` predicts, and the
  goal sat on the slabs without ending the level.
- Three throws that missed ended it with "NICE TRY!" (the failure).
- One throw that knocked the goal off ended it with the medal screen: "1 Throw",
  "GOLD!".

The tested file had CRLF line endings after the first line, like the shipped files (a
copy of the block below has LF endings; whether LF loads is untested).

```
#.\levels\custom\Example.lvl
def
  name = "Plain"
  subtype = 0
end
def
  name = "Goal"
  subtype = 2
end
level
  lab
    lab_id = 1
    name = "<copy both lab keys from a shipped level>"
  end
  global_level
    start_tool_id = 0
    mii_pen_width = 0
    mii_pen_length = 0
  end
  layout
    default = "Plain"
    a = "Plain"
    g = "Goal"
    layer = "
aaa
aaa
"
    layer = "
aaa
aaa
"
    layer = "
aaa
aaa
"
    layer = "
.g.
"
  end
  desc
    name = "$MY_LEVEL_NAME"
    description = "$MY_LEVEL_DESC"
    game_style = "Topple"
  end
  phase
    camera
      index = 0
      position = 0.0, 6.0, 12.0
      look_at = 0.0, 1.0, 0.0
      fixed = true
    end
    tool_data
      name = "Normal"
    end
    rule
      rule_id = "HeightBelow"
      type = 2
      subtype = 4
      target_height = 2.0
      result = 2
    end
    rule
      rule_id = "TargetToolUsedCount"
      target_count = 3
      compare_type = 5
      result = 4
    end
  end
  award_medal_rule
    rule_id = "AwardMedal"
    achievement = 0
    medal_metric = 1
    compare_type = 2
    target_count = 1
  end
end
```

Why each part is there:
- Two `def`s, so the legend names resolve (an unresolved name falls back to `default`)
  [V]. `subtype = 2` makes the goal block a `GoalBlock` [V].
- `lab` and `global_level` are in every shipped level [V, data]; the loader does not
  require them [V], but the game may. Every shipped level uses `lab_id = 1`, and
  `lab/name` names a shipped setting, so copy both from a real level rather than inventing
  them. The `global_level` values are placeholders.
- The layout gives three layers of `Plain`. On each layer the two `aaa` rows join
  along z into one block 3 × 1 × 2 (lowercase letters join along x and z, never across
  layers), so three blocks with one goal cube on top [V, by the layout rules]. The goal's
  centre starts at about y = 3.5, above `target_height = 2.0` [I for the units]; a goal
  that starts at or below the target would probably win at once. The level did not end
  at load [V]. In shipped levels with `HeightBelow`, the
  goals start above the target [V, data].
- The rules sit directly under `level` (the flat form, as in 212 shipped levels). That
  form is read whatever the `game_level` variant index is; with a `game_level` wrapper, a
  wrong index would load no rules at all [V].
- `HeightBelow` with type 2 and subtype mask 0x4 watches goal blocks and fires success
  (0x2) when one falls [V in the game] at or below `target_height` [I: the rule writes 2 (≤)
  into its filter's `compare_type` slot]. Shipped values of `target_height` run from 2.0
  to 8.5; its units and reference point are unknown. The
  shipped levels use the same shape: every `HeightBelow` has result 2 and almost all have
  subtype 4.
- `TargetToolUsedCount` with `compare_type = 5` fires when the throws used equal 3, with
  result 0x4, a failure [V in the game], as in 80 of the 205
  shipped ones. 8 use 0x4|0x8 (a tentative failure that a success can overrule); whether
  a tentative failure ever ends the level is unknown. The constructor does not set
  `compare_type`, so always set it.
- One `AwardMedal`: gold for one throw (`medal_metric` 1 = throws, ≤ 1) [V in the game:
  the medal screen showed "1 Throw" and gold].

What is missing or doubtful:
- Shipped topple levels also carry `level_setup_rule` (`MultiplayerSetup`), the two
  default `impact_rule`s and a `ScoreHeightBelow` rule. Single-player win, loss and medal
  work without them [V]; multiplayer and scoring were not tried.
- `tool_depend = 2` and `delay_result` appear on all 80 shipped `HeightBelow` rules, and
  we do not know what `tool_depend` does; leaving it out may change when the rule is
  checked.
- The `$` strings are localisation keys. A new one will show as raw text or not at all
  (the menus were not checked).
- The level must also be listed in `all_level.header` and in a `.stack` to be reachable
  from the menus (section 7), and the archive must be rebuilt.

## 9. Unknowns

- What sets the `game_level` variant index (LevelHeader+0xD0). Stacks naming
  second and third variants point to the menus.
- How phases advance, and what `initial_phase` does when set.
- Result bits 0x1, 0x20, 0x4000-0x20000 (beyond "score"), the effect of 0x40000 on
  `GetScore`, and what 0x10 does to the entity (vtable +0x74).
- The exact meaning of 0x100 and 0x400 (turn, player, round) in single and multiplayer.
- `tool_depend` (values 2, 20, 130, 132, 256, 384, 770, 1024). It is not a mask of tool
  types from `!default.tools`.
- What vtable +0x1C returns for each entity class (the `group` side of a filter).
- Entity type bits 0x20 and 0x200 (classes not named), and whether 0x8 is the projectile.
- `medal_alert`, `desc/metric`, `desc/difficulty`, `is_primary_metric`,
  `wants_interface_display`.
- `always_enabled`, `disabled`, the `reset_on_*` keys, `delay_result` units, and the flag
  sets used by `Dependent` (`result_set`, `required_set`, `result_global_*`).
- The rule-specific fields of most rule types (`target_height` units, `target_time`
  units, `goal_volume_type` values, `score_multiplier` rules).
- What each `game_style` changes in code.
- Where `def/type` is stored, and the `ent` orientation axis order.
- The enums in spawners (`spawn_driver_type`, `spawn_object_type`,
  `spawn_targeter_type`, `spawn_actor_type`) and in `ai_data`.
- Whether the game runs a level with no rules, camera or `lab`.
