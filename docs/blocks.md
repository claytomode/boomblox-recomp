# Blocks: classes, archetypes, flags and properties

Step 4 of [the decomp plan](decomp-plan.md). It covers how the game builds a block, the
block classes, and the shared definition of each kind of block (its archetype): mass,
friction, flags such as `immobile` or `shatters`, and numeric properties such as
`bomb_strength` and `score`. Addresses are for RBKE69 revision 0. **[V]** and **[I]** are
used as in [binary-map.md](binary-map.md).

Everything here is in [`symbols/RBKE69.txt`](../symbols/RBKE69.txt). The part a mod needs
is also in the SDK header [`mods/sdk/boomblox.h`](../mods/sdk/boomblox.h).

## How a block is made [V]

1. A level holds a list of placed-block records (`PQRS::Data::LevelData::BlockData`,
   0x80 bytes). `BlockData` derives from `BlockArchetype`: its constructor (0x8006A768)
   calls the archetype constructor 0x8006A888, then stores its own vtable 0x80570500.
   When a block is placed, 0x8006A638 copies the archetype's fields (+0x08-+0x2C: mass,
   friction, restitution, subtype, group, color, flags, ...) into the record, so each
   placed block carries its own copy.
2. `Block::Spawn` (0x8015EB78; the name is ours) takes a reference to a record (0x80014738
   reads the pointer) and:
   - calls `PQRS::Block::CreateBlock(record->subtype)`, the subtype copied from the
     archetype;
   - initialises the block through vtable slot +0xB0, passing a copy of the reference;
   - adds the block to the world (0x800E81C4 then 0x800BB2F4) unless the record's flags
     are exactly `immobile` (0x8);
   - if its third argument is set, writes three constants to the block at +0x88, +0x8C
     and +0x90.
3. `PQRS::Block::CreateBlock` (0x8015EA70) switches on the subtype through the jump table
   at 0x805809C8. Each case allocates with its own tag
   (`PQRS::Block::CreateBlock::<Class>::HeapMem`), which is where the class names come
   from:

| Subtype | Class | Size | Constructor | vtable | Slots | Base |
|---|---|---|---|---|---|---|
| 0, 3, 6, 7, 8 | `MobileBlock` | 0x120 | 0x801629DC | 0x805843E0 | 58 | `Block` |
| 1 | `Block` | 0x110 | 0x8015EC48 | 0x80584FF8 | 57 | entity base |
| 2 | `GoalBlock` | 0x120 | 0x80162830 | 0x80582930 | 58 | `MobileBlock` |
| 4 | `VanishBlock` | 0x130 | 0x80164AE0 | 0x805842EC | 59 | `MobileBlock` |
| 9 | `FloatBlock` | 0x120 | 0x80162230 | 0x805841D8 | 58 | `MobileBlock` |
| 11 | `FireworkBlock` | 0x130 | 0x801619C8 | 0x805840E8 | 58 | `MobileBlock` |
| 5, 10 | none: returns null | | | | | |

- The entity base is the class whose constructor is 0x800BAD18 and vtable 0x80586F98. It is
  shared with props, entity markers and projectiles ([classes.md](classes.md)); its name,
  `WorldEnt`, is ours.
- The `MobileBlock` constructor writes bytes at +0x108 (set to 1), +0x109 and +0x10A, a word
  at +0x10C, and floats at +0x110 and +0x114. +0x108-+0x10F lie inside `Block`'s 0x110
  bytes, but `Block::Block` stops at +0x104; whether they are `Block` members set here or
  `MobileBlock`'s own is not known.
- Subtypes 3, 6, 7 and 8 share `MobileBlock`. The archetype names in the levels suggest
  6 is glass (fragile), 7 a bomb, 8 a nuke, and 3 is almost unused [I]
  ([levels.md](levels.md)). Code
  that reads the subtype later must set them apart; that code is not found yet.

### Live check [V]

Counting the objects whose first word is each vtable, in the test suite's save states
(`tools/re/livevt.py`):

| State | Block objects |
|---|---|
| bomb level | 84 `MobileBlock`, 6 `Block` |
| a Create mode level being played with the laser (the 5 test blocks) | 5 `GoalBlock` |
| Bomb Blox level menu | 3 `Block` |
| Create mode, editing | none: the editor shows `EditorBlock`s, a separate class |

When a created level is played, the 5 `EditorBlock`s stay and 5 real `GoalBlock`s are
built next to them. So the editor's plain block probably plays as a `GoalBlock` [I].

## Archetypes [V]

`PQRS::BlockArchetype::Load` (0x801040BC; named by its allocation tags) reads one
archetype from a level's property group. Each field is registered with the group reader
under a key object. Key objects are named globals built at startup by `Key::Key`
(0x80035C68; the name is ours). Decoding their static initializers names 733 keys, the
block keys among them.

| Offset | Key | Type | Notes |
|---|---|---|---|
| +0x08 | `mass` | f32 | |
| +0x0C | `friction` | f32 | |
| +0x10 | `restitution` | f32 | |
| +0x14 | `subtype` | s32 | the `CreateBlock` switch value |
| +0x18 | `group` | int | its own reader, 0x80104488 |
| +0x1C | `color` | int | its own reader, 0x801043BC |
| +0x20 | (flags) | u32 | set by the flag listeners below |
| +0x24 | `spawner` | group | a `SpawnerDataFactoryGroupListener` on this field |
| +0x28 | `impact_vfx_hash` | hash | |
| +0x2C | (properties) | map | id → f32, set by the property listeners below |

Other block keys exist next to these; where they are stored is not mapped yet:
`lifetime`, `gravity_assist`, `type`, `create_effect_hash`, `impact_first_effect_hash`,
`impact_rest_effect_hash`, `lock_subtype` and `health`. `position`, `orientation` and
`size` are read by the `ent` loader (0x80104554) into the placed `BlockData` at +0x40,
+0x50 and +0x60, not into the archetype ([level-format.md](level-format.md)).

### Flags [V]

`Load` walks a registry (map at 0x805F2670, filled by 0x80102A74) of flag keys and their
bit masks. For each entry it creates a `BlockFlagPropertyListener` (factory 0x80103F54,
0xC bytes: vtable, archetype, mask). A true value sets the bit in `flags` (0x80103228);
a false value clears it (0x80103250).

| Mask | Key | Mask | Key |
|---|---|---|---|
| 0x00001 | `transparent` | 0x00400 | `switch_rock_to_gold` |
| 0x00002 | `no_collide` | 0x00800 | `use_alt_model` |
| 0x00004 | `untouchable` | 0x01000 | `invisible` |
| 0x00008 | `immobile` | 0x02000 | `grab_through` |
| 0x00010 | `show_on_hit` | 0x04000 | `grab_by_mii` |
| 0x00020 | `dont_show_score` | 0x08000 | `skinny` |
| 0x00040 | `use_default_color` | 0x10000 | `constrain_x` |
| 0x00080 | `use_letters` | 0x20000 | `constrain_y` |
| 0x00100 | `use_havok_sphere` | 0x40000 | `constrain_z` |
| 0x00200 | `shatters` | | |

### Properties [V]

The same is done for numeric properties: a registry (map at 0x805F2648, filled by
0x80102500) of 15 keys and ids. Each gets a `BlockPropertyPropertyListener` (factory
0x80104008) that stores the value under its id in the archetype's map at +0x2C
(0x80103634).

| Id | Key | Id | Key |
|---|---|---|---|
| 0x00 | `bomb_strength` | 0x08 | `goal_type` |
| 0x01 | `respawn_time` | 0x09 | `touchable_index` |
| 0x02 | `score` | 0x0D | `firework_launch_strength` |
| 0x03 | `rand_score_low` | 0x0E | `owner_locked` |
| 0x04 | `rand_score_high` | 0x0F | `domination_type` |
| 0x05 | `vanish_index` | 0x10 | `fortification_type` |
| 0x06 | `vanish_hits` | 0x12 | `goal_volume_multiplier_id` |
| 0x07 | `nuke_index` | | |

Ids 0x0A-0x0C and 0x11 are not in the registry; nothing loads them by name.

## Not done yet

- The fields of `Block` and `MobileBlock` beyond the constructors, and what their 57-59
  vtable slots do.
- How the code reads the property map (a lookup by id) and the score path
  (`PQRS::Block::GetScore`, `PQRS::Block::OnImpact`; both names are in allocation tags).
- Where the bomb, nuke and glass behaviour reads the subtype.
- A live read of an archetype. The layout above is read from the disassembly only.
