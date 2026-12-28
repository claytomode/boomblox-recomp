# Blocks: decomp notes

The block classes (`PQRS::Block` and the five subclasses `CreateBlock` builds), the
archetype (`PQRS::BlockArchetype`) with its flag and property listeners, and the helper
templates the block TU instantiates. Code: `decomp/src/blocks/*.cpp`, layouts:
`decomp/include/blocks.h`, names: `decomp/names/blocks.txt`. Check with
`python3 tools/decomp/match.py blocks`.

Tags follow `decomp/README.md`: a function is [V] when it is M or ctx; a field offset and
width are [V] when a matched function reads or writes it; names and meanings are [I]
unless a string in the binary gives them.

## Result

90 functions compiled and diffed: **84 M, 5 ctx, 1 unmatched (87.5%)**. All with the
default flags (`Wii/1.0RC1 -O4,p -inline off -fp_contract on`).

- ctx: the five functions that address strings (allocation tags, the "EASTL vector"
  allocator name). Every instruction but the `.data` base and its offsets is exact.
- Unmatched: `Block::IsInWorld` (0x801608F0), 87.5%. The original loads `m_body` one
  slot later than any source shape I tried (8 variants); pure scheduling.
- A few names in the table are outside the block code (0x80013xxx `Ref<BlockData>`
  helpers, the reader's `PropertyListener` constructor, `Block::HasFlag`/`GetSubtype` in
  other TUs). They were emitted by the block sources and matched, so they count.

## Functions

| Address | Mangled | Demangled (ours) | Size | Verdict | Notes |
|---|---|---|---|---|---|
| 80013204 | `__dt__22Ref<Q24PQRS9BlockData>Fv` | Ref<PQRS::BlockData>::~Ref | 0x54 | M |  |
| 80013258 | `Release__22Ref<Q24PQRS9BlockData>Fv` | Ref<PQRS::BlockData>::Release | 0x14 | M |  |
| 80013408 | `Swap__22Ref<Q24PQRS9BlockData>FR22Ref<Q24PQRS9BlockData>` | Ref<PQRS::BlockData>::Swap | 0x14 | M |  |
| 80035B30 | `__ct__Q44PQRS4Core2IO16PropertyListenerFv` | PQRS::Core::IO::PropertyListener::PropertyListener | 0x10 | M |  |
| 800BE544 | `GetSubtype__Q24PQRS5BlockFv` | PQRS::Block::GetSubtype | 0x28 | M | m_data (+0x30) -> archetype subtype (+0x14) |
| 800E9324 | `HasFlag__Q24PQRS5BlockFUi` | PQRS::Block::HasFlag | 0x38 | M | +0xCC |
| 80103228 | `SetFlag__Q24PQRS14BlockArchetypeFUi` | PQRS::BlockArchetype::SetFlag | 0x10 | M | V flags |= mask |
| 80103238 | `HasFlag__Q24PQRS14BlockArchetypeFUi` | PQRS::BlockArchetype::HasFlag | 0x18 | M |  |
| 80103250 | `ClearFlag__Q24PQRS14BlockArchetypeFUi` | PQRS::BlockArchetype::ClearFlag | 0x10 | M |  |
| 80103260 | `GetProperty__Q24PQRS14BlockArchetypeFiPf` | PQRS::BlockArchetype::GetProperty | 0x7c | M |  |
| 80103634 | `SetProperty__Q24PQRS14BlockArchetypeFif` | PQRS::BlockArchetype::SetProperty | 0x4c | M |  |
| 80103F54 | `Create__Q24PQRS25BlockFlagPropertyListenerFPQ24PQRS14BlockArchetypeUi` | PQRS::BlockFlagPropertyListener::Create | 0x58 | ctx | V tag PQRS::BlockArchetype::Load::BlockFlagPropertyListener |
| 80103FAC | `__ct__Q24PQRS25BlockFlagPropertyListenerFPQ24PQRS14BlockArchetypeUi` | PQRS::BlockFlagPropertyListener::BlockFlagPropertyListener | 0x5c | M |  |
| 80104008 | `Create__Q24PQRS29BlockPropertyPropertyListenerFPQ24PQRS14BlockArchetypei` | PQRS::BlockPropertyPropertyListener::Create | 0x58 | ctx | V tag PQRS::BlockArchetype::Load::BlockPropertyPropertyListener |
| 80104060 | `__ct__Q24PQRS29BlockPropertyPropertyListenerFPQ24PQRS14BlockArchetypei` | PQRS::BlockPropertyPropertyListener::BlockPropertyPropertyListener | 0x5c | M |  |
| 8015EA70 | `CreateBlock__Q24PQRS5BlockFUi` | PQRS::Block::CreateBlock | 0x108 | ctx | V tag PQRS::Block::CreateBlock |
| 8015EB78 | `Spawn__Q24PQRS5BlockFRC22Ref<Q24PQRS9BlockData>Pvb` | PQRS::Block::Spawn | 0xd0 | M |  |
| 8015EC48 | `__ct__Q24PQRS5BlockFv` | PQRS::Block::Block | 0x108 | M |  |
| 8015ED50 | `__dt__Q25eastl42vector<Q24PQRS8Element8,Q24PQRS9Allocator>Fv` | eastl::vector<PQRS::Element8,PQRS::Allocator>::~vector | 0x68 | M |  |
| 8015EDB8 | `__dt__Q25eastl46VectorBase<Q24PQRS8Element8,Q24PQRS9Allocator>Fv` | eastl::VectorBase<PQRS::Element8,PQRS::Allocator>::~VectorBase | 0x78 | M |  |
| 8015EE30 | `__dt__27Ref<Q24PQRS13BlockModelRef>Fv` | Ref<PQRS::BlockModelRef>::~Ref | 0x54 | M |  |
| 8015EE84 | `Release__27Ref<Q24PQRS13BlockModelRef>Fv` | Ref<PQRS::BlockModelRef>::Release | 0x14 | M |  |
| 8015EE98 | `__ct__Q25eastl42vector<Q24PQRS8Element8,Q24PQRS9Allocator>Fv` | eastl::vector<PQRS::Element8,PQRS::Allocator>::vector | 0x30 | M |  |
| 8015EEC8 | `__ct__Q25eastl46VectorBase<Q24PQRS8Element8,Q24PQRS9Allocator>Fv` | eastl::VectorBase<PQRS::Element8,PQRS::Allocator>::VectorBase | 0x4c | ctx |  |
| 8015EF14 | `__ct__27Ref<Q24PQRS13BlockModelRef>Fv` | Ref<PQRS::BlockModelRef>::Ref | 0xc | M |  |
| 8015EF20 | `__dt__Q24PQRS5BlockFv` | PQRS::Block::~Block | 0x168 | M |  |
| 8015F088 | `ShutdownPhysics__Q24PQRS5BlockFv` | PQRS::Block::ShutdownPhysics | 0x40 | M |  |
| 8015F0C8 | `CanMove__Q24PQRS5BlockFv` | PQRS::Block::CanMove | 0x68 | M |  |
| 8015F130 | `IsGlass__Q24PQRS5BlockFv` | PQRS::Block::IsGlass | 0x34 | M | I subtype 6 (glass by the level names) |
| 8015F164 | `GetProperty__Q24PQRS5BlockFiPf` | PQRS::Block::GetProperty | 0x48 | M | archetype property by id (score, bomb_strength...) |
| 8015FA18 | `__as__22Ref<Q24PQRS9BlockData>FRC22Ref<Q24PQRS9BlockData>` | Ref<PQRS::BlockData>::operator= | 0x4c | M |  |
| 8015FCF0 | `DestroyRender__Q24PQRS5BlockFv` | PQRS::Block::DestroyRender | 0x58 | M |  |
| 8015FD48 | `UpdateModel__Q24PQRS5BlockFv` | PQRS::Block::UpdateModel | 0x38 | M |  |
| 8015FD80 | `__as__27Ref<Q24PQRS13BlockModelRef>FPQ24PQRS13BlockModelRef` | Ref<PQRS::BlockModelRef>::operator= | 0x50 | M |  |
| 8015FDD0 | `Swap__27Ref<Q24PQRS13BlockModelRef>FR27Ref<Q24PQRS13BlockModelRef>` | Ref<PQRS::BlockModelRef>::Swap | 0x14 | M |  |
| 8015FDE4 | `__ct__27Ref<Q24PQRS13BlockModelRef>FPQ24PQRS13BlockModelRefb` | Ref<PQRS::BlockModelRef>::Ref | 0x3c | M |  |
| 8015FE20 | `AddRef__27Ref<Q24PQRS13BlockModelRef>Fv` | Ref<PQRS::BlockModelRef>::AddRef | 0x14 | M |  |
| 801602F4 | `Update__Q24PQRS5BlockFf` | PQRS::Block::Update | 0x8 | M | +0xE4 returns false |
| 801603A0 | `IsConstrained__Q24PQRS5BlockFv` | PQRS::Block::IsConstrained | 0x14 | M | flags & 0x70000 |
| 801603BC | `SetVisible__Q24PQRS5BlockFb` | PQRS::Block::SetVisible | 0x14 | M | +0x14 |
| 801605FC | `Hide__Q24PQRS5BlockFv` | PQRS::Block::Hide | 0x14 | M | +0x9C |
| 80160610 | `Show__Q24PQRS5BlockFv` | PQRS::Block::Show | 0x5c | M | +0xA0 |
| 8016066C | `AddToHavokWorld__Q24PQRS5BlockFP7hkWorld` | PQRS::Block::AddToHavokWorld | 0x94 | M | +0xA8 |
| 80160700 | `RemoveFromHavokWorld__Q24PQRS5BlockFP7hkWorld` | PQRS::Block::RemoveFromHavokWorld | 0x68 | M | +0xAC |
| 80160768 | `SetPosition__Q24PQRS5BlockFRC7Vector4` | PQRS::Block::SetPosition | 0x4c | M | +0x60 |
| 801607B4 | `GetMass__Q24PQRS5BlockCFv` | PQRS::Block::GetMass | 0x8 | M | +0x28 |
| 801607BC | `GetPosition__Q24PQRS5BlockCFv` | PQRS::Block::GetPosition | 0x3c | M | +0x38 |
| 801607F8 | `GetOrientation__Q24PQRS5BlockCFv` | PQRS::Block::GetOrientation | 0x40 | M | +0x2C |
| 80160838 | `GetLinearVelocity__Q24PQRS5BlockCFv` | PQRS::Block::GetLinearVelocity | 0x3c | M | +0x54 |
| 80160874 | `GetDisplayPosition__Q24PQRS5BlockCFv` | PQRS::Block::GetDisplayPosition | 0x64 | M | +0x58 |
| 801608F0 | `IsInWorld__Q24PQRS5BlockCFv` | PQRS::Block::IsInWorld | 0x40 | 87.5% | +0x50 |
| 80160930 | `GetCollidable__Q24PQRS5BlockCFv` | PQRS::Block::GetCollidable | 0x8 | M | +0x5C |
| 80160938 | `SetOrientation__Q24PQRS5BlockFRC4Quat` | PQRS::Block::SetOrientation | 0x4c | M | +0x68 |
| 80160984 | `SetLinearVelocity__Q24PQRS5BlockFRC7Vector4` | PQRS::Block::SetLinearVelocity | 0x4c | M | +0x64 |
| 80160D24 | `GetSize__Q24PQRS5BlockCFv` | PQRS::Block::GetSize | 0x40 | M | +0x24 |
| 801611EC | `Trigger__Q24PQRS5BlockFRC7Vector4i` | PQRS::Block::Trigger | 0xb8 | M | +0x74 |
| 801612A4 | `OnTrigger__Q24PQRS5BlockFRC7Vector4i` | PQRS::Block::OnTrigger | 0x8 | M | +0xE8 returns false |
| 801619C8 | `__ct__Q24PQRS13FireworkBlockFv` | PQRS::FireworkBlock::FireworkBlock | 0x54 | M |  |
| 80161A1C | `__dt__Q24PQRS11MobileBlockFv` | PQRS::MobileBlock::~MobileBlock | 0x58 | M |  |
| 80161A74 | `__dt__Q24PQRS13FireworkBlockFv` | PQRS::FireworkBlock::~FireworkBlock | 0xb4 | M |  |
| 80162228 | `GetPart28__Q24PQRS11BlockTuningFv` | PQRS::BlockTuning::GetPart28 | 0x8 | M |  |
| 80162230 | `__ct__Q24PQRS10FloatBlockFv` | PQRS::FloatBlock::FloatBlock | 0x44 | M |  |
| 80162274 | `__dt__Q24PQRS10FloatBlockFv` | PQRS::FloatBlock::~FloatBlock | 0x84 | M |  |
| 8016240C | `GetPart10__Q24PQRS11BlockTuningFv` | PQRS::BlockTuning::GetPart10 | 0x8 | M |  |
| 801624F8 | `RemoveFromHavokWorld__Q24PQRS10FloatBlockFP7hkWorld` | PQRS::FloatBlock::RemoveFromHavokWorld | 0x4 | M | +0xAC calls MobileBlock's |
| 801624FC | `Trigger__Q24PQRS10FloatBlockFRC7Vector4i` | PQRS::FloatBlock::Trigger | 0x8 | M | +0x74 returns false |
| 80162504 | `vf98__Q24PQRS10FloatBlockFv` | PQRS::FloatBlock::vf98 | 0x4 | M | +0x98 calls MobileBlock's |
| 80162830 | `__ct__Q24PQRS9GoalBlockFv` | PQRS::GoalBlock::GoalBlock | 0x44 | M |  |
| 80162874 | `__dt__Q24PQRS9GoalBlockFv` | PQRS::GoalBlock::~GoalBlock | 0x58 | M |  |
| 801628CC | `Activate__Q24PQRS9GoalBlockFv` | PQRS::GoalBlock::Activate | 0xbc | ctx | +0xD4 |
| 80162998 | `Deactivate__Q24PQRS9GoalBlockFv` | PQRS::GoalBlock::Deactivate | 0x44 | M | +0xD8 |
| 801629DC | `__ct__Q24PQRS11MobileBlockFv` | PQRS::MobileBlock::MobileBlock | 0x64 | M |  |
| 80162A40 | `Init__Q24PQRS11MobileBlockF22Ref<Q24PQRS9BlockData>Pv` | PQRS::MobileBlock::Init | 0x60 | M | +0xB0 |
| 80162AA0 | `RemoveFromHavokWorld__Q24PQRS11MobileBlockFP7hkWorld` | PQRS::MobileBlock::RemoveFromHavokWorld | 0x68 | M | +0xAC |
| 80162B08 | `Update__Q24PQRS11MobileBlockFf` | PQRS::MobileBlock::Update | 0x9c | M | +0xE4 fuse countdown (m_114) |
| 80162BA4 | `ConsumeNew__Q24PQRS11MobileBlockFv` | PQRS::MobileBlock::ConsumeNew | 0x24 | M | +0x78 |
| 80164124 | `GetPart08__Q24PQRS11BlockTuningFv` | PQRS::BlockTuning::GetPart08 | 0x8 | M |  |
| 80164250 | `GetPart48__Q24PQRS11BlockTuningFv` | PQRS::BlockTuning::GetPart48 | 0x8 | M |  |
| 80164384 | `GetPart68__Q24PQRS11BlockTuningFv` | PQRS::BlockTuning::GetPart68 | 0x8 | M |  |
| 80164A2C | `vf84__Q24PQRS11MobileBlockFv` | PQRS::MobileBlock::vf84 | 0x4 | M | +0x84 calls the base |
| 80164A30 | `IsFragile__Q24PQRS11MobileBlockFv` | PQRS::MobileBlock::IsFragile | 0x34 | M | +0xDC subtype 6 |
| 80164A64 | `GetTypeParam__Q24PQRS11MobileBlockFv` | PQRS::MobileBlock::GetTypeParam | 0x7c | M | +0xE0 |
| 80164AE0 | `__ct__Q24PQRS11VanishBlockFv` | PQRS::VanishBlock::VanishBlock | 0x5c | M |  |
| 80164B3C | `__dt__Q24PQRS11VanishBlockFv` | PQRS::VanishBlock::~VanishBlock | 0x80 | M |  |
| 801758F8 | `__dt__Q24PQRS29BlockPropertyPropertyListenerFv` | PQRS::BlockPropertyPropertyListener::~BlockPropertyPropertyListener | 0x58 | M |  |
| 80175950 | `__dt__Q24PQRS25BlockFlagPropertyListenerFv` | PQRS::BlockFlagPropertyListener::~BlockFlagPropertyListener | 0x58 | M |  |
| 8019DDC8 | `IsActivated__Q24PQRS11MobileBlockFv` | PQRS::MobileBlock::IsActivated | 0x8 | M | +0xEC returns false |
| 8019E86C | `OnProperty__Q24PQRS25BlockFlagPropertyListenerFPQ44PQRS4Core2IO8Property` | PQRS::BlockFlagPropertyListener::OnProperty | 0x9c | M | vtable +0x0C |
| 8019E908 | `OnProperty__Q24PQRS29BlockPropertyPropertyListenerFPQ44PQRS4Core2IO8Property` | PQRS::BlockPropertyPropertyListener::OnProperty | 0x84 | M | vtable +0x0C |
| 801A0344 | `IsActivated__Q24PQRS9GoalBlockFv` | PQRS::GoalBlock::IsActivated | 0x8 | M | +0xEC returns m_118 |

Named but not decompiled (callees and slots): `Block::Init` (+0xB0, 0x8015F2BC, 0x740
bytes), `Block::RebuildModel` (+0xB4, 0x8015FAB0), `MobileBlock::vf98` (0x801647DC),
`BlockArchetype::Load` (0x801040BC; needs the levels system's `GroupLoader` and the
registry map iterators), the Havok accessors and the `Vector4`/`hkVector4` conversions.

## Class layouts

### Size and tail padding [V]

CodeWarrior places a derived class's first member in the base's tail padding (checked
with a scratch compile: base data ending at 0x24 with `sizeof` 0x30 puts the derived
member at 0x24). `Block` contains 16-byte aligned vectors (+0xA0, +0xD0), so its data
ends at 0x108 but `sizeof(Block)` is 0x110. `MobileBlock`'s members start at 0x108,
inside that padding, and end at 0x118, which rounds to 0x120. This resolves the old
+0x118 puzzle: `GoalBlock` (byte at 0x118) and `FloatBlock` (pointer at 0x118) put their
one member at 0x118 and stay 0x120; `VanishBlock` and `FireworkBlock` run past 0x120 and
round to 0x130. All five constructors and `CreateBlock`'s sizes match with this layout.

### RefCounted (root, 8 bytes)

| Off | Type | Name | How known | Tag |
|---|---|---|---|---|
| 0x00 | vptr | | ctor 0x80030E9C stores 0x80570734 | [V] |
| 0x04 | s32 | m_refCount | starts at 1; `Release` deletes at 0 | [V] offset (read in disassembly), name [I] |

### WorldEnt (0x2C; ctor 0x800BAD18, vtable 0x80586F98)

| Off | Type | Name | How known | Tag |
|---|---|---|---|---|
| 0x08 | s32 | m_type | `Block::Block` writes 2 | [V] offset |
| 0x10 | s32 | (HasOwner) | `CanMove` via 0x800C4D58 (!= 0) | [I] (the getter is not decompiled) |
| 0x14 | u8 | m_14 | `MobileBlock::RemoveFromHavokWorld` tests and clears it | [V] |
| 0x18 | WorldEnt* | m_18 | same function calls its +0x84 when m_14 is set | [V] offset, type [I] |
| 0x1C | s32 | (IsEnabled) | 0x800C4D44 (!= 0), starts at 1 | [I] |
| 0x20 | bool | (IsDead) | 0x80066F0C; `Block::Trigger` returns early when set | [I] meaning |

### PQRS::Block (0x110; ctor 0x8015EC48, vtable 0x80584FF8)

| Off | Type | Name | How known | Tag |
|---|---|---|---|---|
| 0x2C | hkRigidBody* | m_body | Havok calls on it (setPosition 0x804EE65C, removeReference in the dtor); world at body+8, collidable at body+0x10, motion at body+0xA0 | [V] offset; Havok identity [I] (Havok address range, layout fits hkRigidBody) |
| 0x30 | Ref<BlockData> | m_data | the record `Spawn` passes to `Init`; read for subtype, flags, size, properties | [V] |
| 0x34 | Ref<BlockModelRef> | m_model | own Ref instance; set by `UpdateModel` | [V] offset; meaning [I] |
| 0x38, 0x3C | s32 | | -1 | [V] |
| 0x40 | eastl::vector<8-byte> | m_40 | ctor/dtor matched; `ClearConstraints` walks it, element word 0 points to an object with a body at +0x2C (another block?) | [V] type, meaning [I] |
| 0x50 | s32 | | 0 | [V] |
| 0x54 | object* | m_54 | dtor: virtual +0xC(0), then delete | [V] |
| 0x58 | byte | | `Init` writes 0 | [I] |
| 0x5C | BlockRender* | m_5C | `SetVisible`/`Show`/`Hide` go through it; deleted by `DestroyRender` | [V] offset, name [I] |
| 0x60 | object* | m_60 | deleted by the dtor | [V] |
| 0x64 | u8, 0x68 s32 | | 0 | [V] |
| 0x6C | object* | m_6C | deleted first by the dtor; slot +0xA4 forwards to it unless subtype 1 | [V] |
| 0x70 | u8 | | 0 | [V] |
| 0x74, 0x7C | s32 | | 11 | [V] |
| 0x78 | s32 | | 0 | [V] |
| 0x80 | RefPtr<BlockData> | m_ownData | private copy of the BlockData, made on change (`GoalBlock::Activate` copies it and sets grab_by_mii; slot +0xBC does the same for m_84) | [V] |
| 0x84 | s32 | m_84 | -1; slot +0xBC compares and stores its argument here before copying the data (colour?) | [V] offset, meaning [I] |
| 0x88, 0x8C, 0x90 | f32 | | 1.0, 0, 0; `Spawn(..., true)` sets 0.1, 1.1, 15.0 | [V] |
| 0xA0 | 0x30 struct | m_A0 | two vectors, floats (0.8, -0.5, 0.1), a byte | [V] |
| 0xD0 | 0x30 struct | m_D0 | two vectors, two floats, a byte | [V] |
| 0x100 | u32 | | zeroed by its ctor | [V] |
| 0x104 | s32 | | 0 | [V] |

### MobileBlock (0x120; ctor 0x801629DC, vtable 0x805843E0) and subclasses

| Class | Off | Type | Name | How known | Tag |
|---|---|---|---|---|---|
| MobileBlock | 0x108 | u8 | m_108 | 1 at construction; `ConsumeNew` (+0x78) returns it once and clears it | [V] |
| | 0x109, 0x10A | u8 | | 0; `Update` clears 0x10A every frame | [V] |
| | 0x10C | s32 | | 0 | [V] |
| | 0x110 | f32 | | 0 | [V] |
| | 0x114 | f32 | m_114 (fuse) | 1e37 = off (ctor, `Init`); `Update` subtracts dt and calls `Trigger(GetPosition(), 0)` below 0 | [V] |
| GoalBlock | 0x118 | bool | m_118 (activated) | `Activate` sets, `Deactivate` clears, slot +0xEC returns it | [V] |
| FloatBlock | 0x118 | FloatPhysics* | | released through 0x8008BCAC by the dtor | [V] |
| VanishBlock | 0x118 | f32 | | 1.0 | [V] |
| | 0x124 | f32 | | 0 | [V] |
| | 0x128 | RefPtr<BlockData> | | reset by the dtor | [V] |
| | 0x12C | u8 | | 0 | [V] |
| FireworkBlock | 0x118 | u8 | | 0 | [V] |
| | 0x11C, 0x120 | f32 | | 0 | [V] |
| | 0x124 | object* | | dtor: virtual +0xC(0), delete | [V] |

### PQRS::BlockArchetype (0x3C; ctor 0x8006A888) and BlockData (0x80)

| Off | Type | Name | How known | Tag |
|---|---|---|---|---|
| 0x14 | s32 | m_subtype | `Spawn`, `IsGlass`, `GetSubtype` | [V] |
| 0x20 | s32 | m_flags | `SetFlag`/`ClearFlag`/`HasFlag`; signed (`Spawn` uses `cmpwi`) | [V] |
| 0x2C | sorted vector of {s32 id, f32 value} | m_properties | `GetProperty` reads value at +4 of the found element; `end()` is word +4 | [V] |
| 0x08-0x28 | mass, friction, restitution, group, color, spawner, impact_vfx_hash | | docs/blocks.md (the archetype ctor and `Load`) | [V] in docs, not by a match here |
| BlockData 0x60 | Vector4 | m_size | `GetSize` (+0x24) copies it | [V] offset; levels.h calls it the half size [I] |

## For mods

- **Read a block's archetype values:** `Block::GetProperty(id, &out)` (0x8015F164) or
  `BlockArchetype::GetProperty` (0x80103260) for `score`, `bomb_strength`, ... (ids in
  `mods/sdk/boomblox.h`). Missing ids give 0 and false.
- **Flags:** `Block::HasFlag(mask)` is vtable +0xCC (reads `m_data->m_flags`).
  `BlockArchetype::SetFlag/ClearFlag` change the shared record, so every block of that
  record changes. To change one block, do what `GoalBlock::Activate` does: copy the
  BlockData into `m_ownData` (+0x80) and set the flag there.
- **Transform:** vtable +0x38 `GetPosition`, +0x2C `GetOrientation`, +0x54
  `GetLinearVelocity`, +0x28 `GetMass`, +0x60 `SetPosition`, +0x64 `SetLinearVelocity`,
  +0x68 `SetOrientation`. All go through the Havok body at +0x2C.
- **Visibility:** +0x14 `SetVisible(bool)`, +0x9C `Hide`, +0xA0 `Show` (respects the
  invisible flag 0x1000).
- **Hit / detonation hook:** +0x74 `Trigger(pos, source)`; it returns early on dead
  entities, switches rock-to-gold models, then calls +0xE8 `OnTrigger`. `FloatBlock`
  overrides `Trigger` to do nothing. A fuse on any `MobileBlock` is +0x114 (set a
  positive time to make it go off; 1e37 = off), counted down by +0xE4 `Update(dt)`.
- **Goal blocks:** +0xD4 `Activate`, +0xD8 `Deactivate`, +0xEC `IsActivated` (false
  for every other MobileBlock class).
- **Creation:** `Block::Spawn(ref, arg, bool)` (0x8015EB78) and
  `Block::CreateBlock(subtype)` (0x8015EA70); blocks whose flags are exactly `immobile`
  are not added to the world.
- **Havok world:** +0xA8 `AddToHavokWorld(w)` / +0xAC `RemoveFromHavokWorld(w)`; blocks
  with constrain_x/y/z (0x70000) are also registered with the axis-constraint manager
  at 0x805F9BAC (0x8015E56C add, 0x8015E8D4 remove).

## Open questions

- Slots +0x0C, +0x10, +0x20, +0x30, +0x3C, +0x40, +0x7C, +0x80, +0x88, +0xA4, +0xB8,
  +0xBC, +0xC4, +0xD0, +0xE0 (Block) are not decompiled; `Init` (+0xB0) is the big one
  (0x740 bytes) and would name most remaining Block fields.
- `BlockArchetype::Load` was not attempted: it needs the levels system's `GroupLoader`
  and the flag/property registry map iterators.
- `m_A0`/`m_D0` (two 0x30 structs with vectors and floats) and `m_40` (8-byte elements
  pointing at other blocks) are unnamed. `m_40` looks like the block's constraint or
  contact list (`ClearConstraints` 0x80161048 walks it).
- The `BlockTuning` parts (0x805E3DEC + 0x08/0x10/0x28/0x48/0x68) and what
  `MobileBlock::GetTypeParam` (+0xE0) returns for subtypes 6, 7 and 11.
- `Ref<T>` vs `RefPtr<T>`: two smart pointer templates with identical code are both
  instantiated for `BlockData`. They may really be one template over `const BlockData`
  and `BlockData`; the mangled names would change.
- `IsInWorld` (87.5%): scheduling only.
- Cross-system names: `RefCounted`, `Ref<T>`, `RefPtr<T>` and `Vector4` are declared in
  both blocks.h and levels.h (guarded); `archetype.cpp` includes levels.h with
  `BB_BLOCKS_ARCHETYPE_ONLY`. If levels.h changes these, archetype.cpp may need adapting.
