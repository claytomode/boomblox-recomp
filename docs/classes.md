# Classes: vtables, constructors and allocation tags

Step 2 of [the decomp plan](decomp-plan.md), the naming pass: pair each vtable with the
constructor that installs it and with the tag of the `new` that creates the object. That
names the game's classes and gives their object sizes and some of their base classes.
Addresses are for RBKE69 revision 0. **[V]** and **[I]** are used as in
[binary-map.md](binary-map.md).

The names are in [`symbols/RBKE69.txt`](../symbols/RBKE69.txt), in the "Classes" section.
To rebuild the full tables, which go in `build/` because they quote game strings:

```sh
build/venv/bin/python tools/re/classes.py orig/main.dol --map build/symbols/symbols.map --out build/classes
```

- `classes.tsv`: one row per vtable, with slot count, class, object size, constructors,
  base vtable, base class and every tag seen.
- `allocs.tsv`: every allocation site, with allocator, size, tag and constructor.
- `symbols.txt`: the lines that were merged into the symbols file.

## How the game allocates [V]

Game objects are created with `operator new(size, tag)` at **0x802E8848**:

```
li   r3, 0x340                  # object size
addi r4, r31, 0x4F7C            # "PQRS::Data::ToolData::ThrowProjectileTool::HeapMem"
bl   0x802E8848                 # operator new
cmpwi r3, 0 ; beq skip
...
bl   0x80158E2C                 # ThrowProjectileTool::ThrowProjectileTool(r3 = object)
```

This was read at 0x801268C0. A constructor first calls its base class constructor with
`this`, then stores its own vtable at `this+0`. In `BallModel::BallModel` (0x8000DC80),
for example, the store `stw r4,0(r29)` of 0x805703C8 comes right after the call to the
base constructor [V].

Four more functions take a tag in r4 [I]:

| Function | Sites | What calls it |
|---|---|---|
| 0x800399E8 | 112 | mostly data loading (`PQRS::Data`, `Core::IO`) |
| 0x8001C510 | 52 | data and save code |
| 0x802E89FC | 45 | `PQRS::IO`, `LevelBuffer`, `MetaGame`; maybe `new[]` |
| 0x80066340 | 15 | the editor's undo commands |

## What a tag names [I]

A tag is `<allocating scope>::<what>::HeapMem`:

- `PQRS::Data::ToolData::ThrowProjectileTool` is a `ThrowProjectileTool` allocated in
  `PQRS::Data::ToolData`.
- `PQRS::Block::CreateBlock::Block` is a `Block` allocated in `Block::CreateBlock`.
- Some tags stringify the whole new-expression:
  `PQRS::Editor::GameCam(cVector::GetZero(), …)`.

So the class is the last component, without arguments, not the full tag. The namespace
of the class itself is usually unknown, so the symbol names leave it out. When one type
name is claimed by several vtables, the name is qualified with the tag's scope, and the
symbol's note says "named after its allocation scope". This happens for a template's
`new T`, objects allocated in the AI state machines' `Init` methods (for example a
steering object, the base of `ManualSteering` [I]), and each `RuleData…::CreateRule`.

## Results

| | Count |
|---|---|
| vtables (binary-map.md) | 1,239 |
| allocation sites with a tag | 1,146 of 1,247 |
| allocation sites with a constructor found | 1,186 |
| vtables paired with an allocation | 390 |
| vtables named (one clear type name) | 295 |
| constructors named | about 290 |
| named classes whose base vtable is known | 223 vtables have a base; 24 bases are named |

Most of the 849 unpaired vtables are library classes (Havok, Lion, EA audio and
framework) or game classes that are never created with a tagged `new`. That includes
base classes, objects built inside another object, and objects made by factories that
call an untagged allocator. The constant tracker also forgets registers at switch cases,
so the block classes built by `CreateBlock` were named by hand ([blocks.md](blocks.md)).

### Checked in a running game [V]

`classes.py` names were checked with `tools/re/livevt.py` against cached save states
from the test suite (`build/test-cache/`). In
a full memory snapshot, the number of words equal to each vtable address counts the live
objects of that class:

| Class (vtable) | Live objects | Note |
|---|---|---|
| `EditorBlock` (0x80577BF8) | 6 while editing; 5 while that level is played | |
| `BevelBlockModelStatic` (0x80570164) | 6 and 5 in the same states; 90 in a level with 90 blocks; 14 in a menu with 3 `Block`s | About one per visible block (a played created level's `EditorBlock` and `GoalBlock` share one), with extras in menus [I] |
| `EditorWorld` (0x805774B0), `GameCam` (0x80585948) | 1 each in Create mode | |
| `ShellCam` (0x80599868) | 1 in a menu state | Base `GameCam`, same size 0x6C0 |
| `Prop` (0x805844D0) | 52 in levels being played | |
| `Block` (0x80584FF8), `EntPos` (0x80583EC0), `World` (0x80585740) | at least 1 each | |
| `ThrowProjectileTool` (0x80583890), `BeamTool` (0x80583F70) | | Already seen in levels (tools/gamestate) |

These entries are tagged V in the symbols file. Everything else from `classes.py` is I.

## Findings for the next steps [I]

- **World entities** share one base vtable, 0x80586F98 (named `WorldEnt` here; the name
  is ours). Their constructors all store it first:

  | Class | vtable | Slots | Size | Constructor |
  |---|---|---|---|---|
  | `Block` | 0x80584FF8 | 57 | 0x110 | 0x8015EC48, called from `Block::CreateBlock` |
  | `Prop` | 0x805844D0 | 44 | 0x90 | 0x800E969C |
  | `EntPos` | 0x80583EC0 | 42 | 0x50 | 0x800FF920 |
  | `Projectile` | 0x80585580 | 50 | 0x6C | 0x800E8548 |
  | `Bomb` (derives from `Projectile`) | 0x805854B0 | 50 | 0xC0 | 0x800E93AC |

  Blocks are the starting point of step 4. In one saved state only 3 objects carry the
  `Block` vtable itself. The block types turned out to be subclasses built by
  `PQRS::Block::CreateBlock` ([blocks.md](blocks.md)). Their allocations are tagged, but
  the tag is loaded from a register set before a switch, which `classes.py` does not
  follow, so its tagged count is a lower bound.
- **Block models:** `BevelBlockModelStatic` (0x80570164, size 0x28), `BallModel`
  (0x805703C8, 0x40) and `BevelBlockModelColorWheel` (0x80570188, 0xD0).
- **Block data:** `BlockArchetype::Load` registers `BlockPropertyPropertyListener` and
  `BlockFlagPropertyListener` (0x805836D8 and 0x805836E8). These are the most numerous
  live objects in one saved state (683 and 615), one per block property and flag. They are
  the way into the block property names.
- **Tools:** `ThrowProjectileTool` (0x80583890, 45 slots, size 0x340) derives from the
  vtable at 0x80583DE8, which the `ProjectileTool` base constructor 0x80156388 stores.
  The editor's tools (`AddTool`, `MoveTool`, `ScaleTool`, `RotateTool`, `BoxSelectTool`,
  `EyeDropperTool`, `PropertyTool`, `RemoveTool`, `UsePlaneTool`) are named too.
- **Create mode:**
  - The editor entities are named: `EditorBlock` (0x190), `EditorProp` (0x140),
    `EditorMii`, `EditorGoalVolume`, `EditorEntPos` (0x100) and `EditorBuildZone` (0x6C).
  - So are the undo commands: `AddEntCommand`, `MoveEntCommand`, `RemoveEntCommand`,
    `RotateEntCommand`, `SetPropertyCommand` and `ScaleBlockCommand`.
  - Save records: `GoalVolumeData` → `EditorGoalVolumeData`, `CameraData` (0x70).
- **Data files:** the `Core::IO` reader classes are named: `TextReader` (0x805702C8),
  `BinaryReader` (0x805702D8), `Group` and `Property`. So are the many
  `…PropertyListener` and `…GroupListener` classes that map file properties to fields.

## Limits

- A constructor is found only when it receives the new object in r3 right after the
  allocation, on the fall-through path. Objects built through a factory or placement
  `new`, or as members, are missed.
- A class's own vtable is taken to be the last vtable its constructor stores at offset
  0. A class with multiple inheritance also stores vtables at other offsets; those are
  not used yet.
- The "base vtable" is the one stored by a function that the constructor calls with
  `this` before its own store. A member-initialising helper could be mistaken for a
  base constructor.
- Overloaded constructors share a name, for example the two `Group::Group`.
- The live check counts words equal to a vtable address anywhere in memory. A pointer to
  a vtable stored outside an object would be counted too, so treat small counts as "at
  least one".
