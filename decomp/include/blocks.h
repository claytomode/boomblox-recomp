// Blocks and block archetypes for the Boom Blox decomp (RBKE69 rev 0).
// Layouts are read from the constructors and destructors; every field is commented
// with its offset. See decomp/notes/blocks.md for what each name rests on.
#ifndef BB_BLOCKS_H
#define BB_BLOCKS_H

#include "common.h"

// ---------------------------------------------------------------------------------
// Small shared types (outside the block code; only what blocks call)
// ---------------------------------------------------------------------------------

// The game's intrusive reference count root (ctor 0x80030E9C, vtable 0x80570734).
// Every entity and data record derives from it. levels.h declares RefCounted and Ref
// too; a file that includes both gets levels.h's.
#ifndef BB_LEVELS_H
struct RefCounted {
    virtual ~RefCounted();  // 0x8001329C
    s32 m_refCount;         // 0x04, starts at 1

    RefCounted();
    void AddRef();   // 0x80013328
    void Release();  // 0x8001326C: --m_refCount == 0 -> virtual delete
};
#endif

// Data records (PQRS::Data): RefCounted with a vtable of their own.
struct Data : RefCounted {};

// ---------------------------------------------------------------------------------
// Archetype: the shared definition of a block kind (PQRS::BlockArchetype, 0x3C bytes)
// ---------------------------------------------------------------------------------
namespace PQRS {

// One entry of the archetype's property table: id -> value (8 bytes).
struct PropertyPair {
    s32 first;   // 0x00 property id (BB_BLOCK_PROP_*)
    f32 second;  // 0x04 value
    PropertyPair(const s32& id, const f32& value);  // 0x801039A8
};

// A sorted vector of PropertyPair (EASTL vector_map style; 0x10 bytes).
struct PropertyMap {
    PropertyPair* mpBegin;     // 0x00
    PropertyPair* mpEnd;       // 0x04
    PropertyPair* mpCapacity;  // 0x08
    u32 mAllocator;            // 0x0C
    PropertyMap();                                   // 0x8006A914
    PropertyPair* find(const s32& id);               // 0x801032E4
    PropertyPair* end();                             // 0x801032DC
    PropertyPair* insert(const PropertyPair& p);     // 0x80103680
};

struct BlockArchetype : ::Data {
    f32 m_mass;          // 0x08 "mass", default 1.0
    f32 m_friction;      // 0x0C "friction", default 0.5
    f32 m_restitution;   // 0x10 "restitution", default 0.2
    s32 m_subtype;       // 0x14 "subtype": the CreateBlock switch value
    s32 m_group;         // 0x18 "group", default -1
    s32 m_color;         // 0x1C "color", default 8
    s32 m_flags;         // 0x20 flag bits (BB_BLOCK_FLAG_*); signed (Spawn: cmpwi)
    u32 m_spawner;       // 0x24 "spawner" group (own type, ctor 0x800693BC)
    u32 m_impactVfx;     // 0x28 "impact_vfx_hash"
    PropertyMap m_properties;  // 0x2C id -> f32 ("score", "bomb_strength", ...)

    void SetFlag(u32 mask);                       // 0x80103228
    void ClearFlag(u32 mask);                     // 0x80103250
    bool HasFlag(u32 mask);                       // 0x80103238
    bool GetProperty(s32 id, f32* out);           // 0x80103260
    void SetProperty(s32 id, f32 value);          // 0x80103634
#ifdef BB_LEVELS_H
    BlockArchetype();                                      // 0x8006A888
    void Load(PQRS::Data::LevelFile* file, Core::IO::Group* g);  // 0x801040BC
#endif
};



}  // namespace PQRS

// The archetype's flag and property listeners need the data reader's types (levels.h).
#ifdef BB_LEVELS_H
namespace PQRS {
// One listener per flag key: sets or clears a bit of the archetype's flags (0xC bytes).
struct BlockFlagPropertyListener : Core::IO::PropertyListener {
    BlockArchetype* m_archetype;  // 0x04
    u32 m_mask;                   // 0x08
    BlockFlagPropertyListener(BlockArchetype* a, u32 mask);
    virtual bool OnProperty(Core::IO::Property* p);
    static BlockFlagPropertyListener* Create(BlockArchetype* a, u32 mask);
};

// One listener per property key: stores a float under its id (0xC bytes).
struct BlockPropertyPropertyListener : Core::IO::PropertyListener {
    BlockArchetype* m_archetype;  // 0x04
    s32 m_id;                     // 0x08
    BlockPropertyPropertyListener(BlockArchetype* a, s32 id);
    virtual bool OnProperty(Core::IO::Property* p);
    static BlockPropertyPropertyListener* Create(BlockArchetype* a, s32 id);
};
}  // namespace PQRS
#endif

// A file that only needs the archetype (and includes levels.h) defines
// BB_BLOCKS_ARCHETYPE_ONLY before including this header.
#ifndef BB_BLOCKS_ARCHETYPE_ONLY


// Vector helpers used by the block members: a 16-byte vector (16-byte aligned, which is
// what rounds Block up to 0x110 and MobileBlock up to 0x120).
// The game's 16-byte vector (tools.txt: Vector4; levels.h declares it too).
struct hkVector4;
struct hkRotation;
#ifndef BB_LEVELS_H
struct Vector4 {
    f32 x, y, z, w;
    Vector4();                              // 0x80008E98 (empty)
    Vector4(f32 x, f32 y, f32 z);           // 0x80008E14 (sets w from a constant)
    Vector4(const Vector4& v);              // 0x80009100
    Vector4& operator=(const Vector4& v);   // 0x80008CCC
    Vector4(const hkVector4& v);            // 0x80027790
} __attribute__((aligned(16)));
#endif

// A second 16-byte vector type with its own empty constructor (0x80009BB4); tools.txt
// gives 0x80008E98 to Vector4's.
struct VecB {
    f32 x, y, z, w;
    VecB();
} __attribute__((aligned(16)));

#ifndef BB_LEVELS_H
struct Quat {
    f32 x, y, z, w;
    Quat(const hkRotation& r);  // 0x80091540
} __attribute__((aligned(16)));
#endif

// Havok math types, converted to and from the game's own.
struct hkVector4 {
    f32 v[4];
    hkVector4(const Vector4& v);  // 0x80020AB4
} __attribute__((aligned(16)));
struct hkQuaternion {
    f32 v[4];
    hkQuaternion(const Quat& q);  // 0x80026E70
} __attribute__((aligned(16)));
struct hkTransform {
    const hkRotation& getRotation() const;  // 0x800916C8 (offset 0: empty)
};
struct hkRigidBody;
struct hkWorld {
    void addEntity(hkRigidBody* body, int activation);  // 0x804FEB90
    void removeEntity(hkRigidBody* body);               // 0x804FFDF4
};
struct hkCollidable;

// Havok rigid body (the block's physics body at Block +0x2C). These are the out-of-line
// copies of Havok's inline accessors that the game calls.
struct hkRigidBody {
    hkWorld* getWorld() const;                    // 0x8008BC9C (+0x08)
    hkCollidable* getCollidable();                // 0x8008C0A8 (+0x10)
    const hkTransform& getTransform() const;      // 0x8008C068
    const hkVector4& getPosition() const;         // 0x800BCD58
    const hkVector4& getLinearVelocity() const;   // 0x800D0E54
    f32 getMass() const;                          // 0x80092A3C (1 / inverse mass)
    void setPosition(const hkVector4& p);         // 0x804EE65C
    void setRotation(const hkQuaternion& q);      // 0x804EE6A0
    void setLinearVelocity(const hkVector4& v);   // 0x800E806C
};
void hkReferencedObject_RemoveReference(hkRigidBody* body);  // 0x805092DC

// A smart pointer to a reference-counted object. The game instantiates it per type; the
// copies used by blocks are listed in decomp/names/blocks.txt.
#ifndef BB_LEVELS_H
template <class T>
struct Ref {
    T* m_p;  // 0x00

    Ref();
    Ref(T* p, bool addRef);
    Ref(const Ref& o);
    ~Ref();
    Ref& operator=(const Ref& o);
    Ref& operator=(T* p);
    void Swap(Ref& o);
    void AddRef();
    void Release();
    T* Get() const;
    T& operator*() const;
    bool IsValid() const;
};
#endif

// A second smart pointer template, used for a block's private copy of its BlockData
// (Block +0x80, VanishBlock +0x128). Its copies are at 0x8008B7C4 (ctor), 0x80046524
// (dtor), 0x80096990 (operator=), 0x80096988 (Get), 0x80162988 (operator!).
// levels.h declares a subset under the same name.
#ifndef BB_LEVELS_H
template <class T>
struct RefPtr {
    T* m_p;  // 0x00
    RefPtr();
    RefPtr(T* p, bool addRef);
    ~RefPtr();
    RefPtr& operator=(T* p);
    void Swap(RefPtr& o);
    T* Get() const;
    bool operator!() const;
};
#endif



#ifndef BB_LEVELS_H
namespace PQRS {
struct Allocator {
    u32 m_0;
    Allocator(const char* name);  // 0x80009F24 (empty)
    void deallocate(void* p, unsigned long n);  // 0x80009E54
};
}  // namespace PQRS
#endif

namespace eastl {
template <class T, class A>
struct VectorBase {
    T* mpBegin;     // 0x00
    T* mpEnd;       // 0x04
    T* mpCapacity;  // 0x08
    A mAllocator;   // 0x0C
    VectorBase();
    ~VectorBase();
};
template <class T, class A>
struct vector : VectorBase<T, A> {
    vector();
    ~vector();
    void DestroyValues(T* first, T* last);
};
}  // namespace eastl

namespace PQRS {
// The placed block record (PQRS::Data::LevelData::BlockData, 0x80 bytes): an archetype
// copy plus position (+0x40), orientation (+0x50) and size (+0x60).
struct BlockData : BlockArchetype {
    Vector4 m_position;  // 0x40 "position" (ent loader)
    Quat m_orientation;  // 0x50 "orientation"
    Vector4 m_size;      // 0x60 "size"
    u8 m_70[0x10];       // 0x70
    BlockData(const BlockData& o);  // 0x80014204
    virtual ~BlockData();
};
}  // namespace PQRS

// ---------------------------------------------------------------------------------
// Entities
// ---------------------------------------------------------------------------------

// The world entity base shared by blocks, props, entity markers and projectiles
// (ctor 0x800BAD18, vtable 0x80586F98; "WorldEnt" is the repo's name). 0x2C bytes.
struct WorldEnt : RefCounted {
    s32 m_type;     // 0x08 entity type bits (2 = block)
    s32 m_0C;       // 0x0C -1
    s32 m_10;       // 0x10
    u8 m_14;        // 0x14 set while m_18 holds this entity
    WorldEnt* m_18; // 0x18 released through its +0x84 by MobileBlock::RemoveFromHavokWorld
    s32 m_1C;       // 0x1C 1
    bool m_20;      // 0x20 IsDead; Block::Trigger does nothing once set
    void* m_24;     // 0x24 released by the destructor (0x800BAEC4)
    s32 m_28;       // 0x28

    WorldEnt();
    virtual ~WorldEnt();
    // Virtual slots in vtable order (+0x08 is the destructor). Names are given as the
    // block overrides are understood; vfXX are not decompiled yet.
    virtual void vf0C();  // +0x0C
    virtual void vf10();  // +0x10
    virtual void SetVisible(bool visible);  // +0x14
    virtual void vf18();  // +0x18
    virtual void vf1C();  // +0x1C
    virtual void vf20();  // +0x20
    virtual Vector4 GetSize() const;  // +0x24 (Block: the BlockData size)
    virtual f32 GetMass() const;  // +0x28
    virtual Quat GetOrientation() const;  // +0x2C
    virtual void vf30();  // +0x30
    virtual void vf34();  // +0x34
    virtual Vector4 GetPosition() const;  // +0x38
    virtual void vf3C();  // +0x3C
    virtual void vf40();  // +0x40
    virtual void vf44();  // +0x44
    virtual u32 GetSubtype();  // +0x48 (Block: archetype subtype)
    virtual void vf4C();  // +0x4C
    virtual bool IsInWorld() const;  // +0x50 (Block: the body is in a Havok world)
    virtual Vector4 GetLinearVelocity() const;  // +0x54
    virtual Vector4 GetDisplayPosition() const;  // +0x58 (world override first)
    virtual void* GetCollidable() const;  // +0x5C
    virtual void SetPosition(const Vector4& p);  // +0x60
    virtual void SetLinearVelocity(const Vector4& v);  // +0x64
    virtual void SetOrientation(const Quat& q);  // +0x68
    virtual void vf6C();  // +0x6C
    virtual void vf70();  // +0x70
    virtual bool Trigger(const Vector4& pos, int source);  // +0x74 (MobileBlock: fuse runs out)
    virtual bool ConsumeNew();  // +0x78 (MobileBlock: m_108, once)
    virtual void vf7C();  // +0x7C
    virtual void vf80();  // +0x80
    virtual void vf84();  // +0x84
    virtual void vf88();  // +0x88
    virtual void vf8C();  // +0x8C
    virtual void vf90();  // +0x90
    virtual void vf94();  // +0x94
    virtual void vf98();  // +0x98
    virtual void Hide();  // +0x9C
    virtual void Show();  // +0xA0 (unless the invisible flag is set)
    virtual void vfA4();  // +0xA4
    virtual void AddToHavokWorld(hkWorld* w);  // +0xA8
    virtual void RemoveFromHavokWorld(hkWorld* w);  // +0xAC
    virtual void Init(Ref<PQRS::BlockData> data, void* arg);  // +0xB0
    virtual void RebuildModel(bool alt);  // +0xB4
    virtual void vfB8();  // +0xB8
    virtual void vfBC();  // +0xBC
    virtual void vfC0();  // +0xC0
    virtual void vfC4();  // +0xC4
    virtual void vfC8();  // +0xC8
    virtual bool HasFlag(u32 mask);  // +0xCC archetype flag test
    virtual void vfD0();  // +0xD0
    virtual void Activate();  // +0xD4 (GoalBlock)
    virtual void Deactivate();  // +0xD8 (GoalBlock)
    virtual bool IsFragile();  // +0xDC (MobileBlock: subtype 6)
    virtual f32 GetTypeParam();  // +0xE0 (MobileBlock: tuning value for subtypes 6, 7, 11)
    virtual bool Update(f32 dt);  // +0xE4
    virtual bool OnTrigger(const Vector4& pos, int source);  // +0xE8
    void UnlinkOwner();  // 0x800F05B8
    bool HasOwner() const;   // 0x800C4D58: m_10 != 0
    bool IsEnabled() const;  // 0x800C4D44: m_1C != 0
    bool IsDead() const;     // 0x80066F0C: m_20 [I name]
};

struct World {
    void AddEnt(WorldEnt* e);     // 0x800BB2F4
    void RemoveEnt(WorldEnt* e);  // 0x800BB7F4
    const Vector4* FindDisplayPosition(const WorldEnt* e);  // 0x800BB760
};
World* GetWorld();  // 0x800E81C4

namespace PQRS {

struct BlockModel;


// A polymorphic owned object (deleted through its virtual destructor).
struct Owned {
    virtual ~Owned();
    virtual void Shutdown(int);
};



// Two vectors and three floats (Block +0xA0).
struct BlockMotion {
    Vector4 m_0;    // 0x00
    Vector4 m_10;   // 0x10
    f32 m_20;    // 0x20
    f32 m_24;    // 0x24
    f32 m_28;    // 0x28
    u8 m_2C;     // 0x2C
    BlockMotion(f32 a, f32 b, f32 c);  // 0x800CCD48
};

// Two vectors and two floats (Block +0xD0).
struct BlockMotion2 {
    VecB m_0;    // 0x00
    VecB m_10;   // 0x10
    f32 m_20;    // 0x20
    f32 m_24;    // 0x24
    u8 m_28;     // 0x28
    BlockMotion2();  // 0x8001ACE0
};

// One word, zeroed (Block +0x100; ctor 0x800E2814).
struct BlockWord {
    u32 m_0;
    BlockWord();
};

struct Element8 {
    u32 a, b;
};

// What Block +0x34 points to (reference counted; set by 0x8015FD48).
struct BlockModelRef : RefCounted {};

// The block's render object (Block +0x5C).
struct BlockRender {
    virtual ~BlockRender();
    void SetVisible(bool visible);  // 0x8000F344
    void Hide();                    // 0x800E905C: SetVisible(false)
};

struct Block;
BlockModelRef* LookupBlockModel(Block* b);  // 0x80108AE4

// The manager of blocks with constrain_x/y/z flags (0x805F9BAC).
struct AxisConstraints {
    u8 m_0[0x20];  // size not known; more than 8 bytes (it is not in small data)
    void Add(Block* b, hkWorld* w);     // 0x8015E56C
    void Remove(Block* b, hkWorld* w);  // 0x8015E8D4
};
extern AxisConstraints g_axisConstraints;

// Global block tuning (pointer at 0x805E3DEC, r13-0x5314). Each part starts with a
// float that MobileBlock::GetTypeParam returns; what the parts mean is not known.
struct BlockTuningPart {
    f32 m_0;
};
struct BlockTuning {
    u8 m_0[0x80];
    BlockTuningPart* GetPart08();  // 0x80164124 (subtype 7, bomb [I])
    BlockTuningPart* GetPart10();  // 0x8016240C (FloatBlock code)
    BlockTuningPart* GetPart28();  // 0x80162228 (subtype 11, firework)
    BlockTuningPart* GetPart48();  // 0x80164250 (subtype 6, glass [I])
    BlockTuningPart* GetPart68();  // 0x80164384
};
BlockTuning* GetBlockTuning();  // 0x800110DC

// PQRS::Block: the base block class (0x110 bytes, vtable 0x80584FF8).
struct Block : WorldEnt {
    hkRigidBody* m_body;              // 0x2C Havok rigid body
    Ref<BlockData> m_data;            // 0x30 the BlockData record it was spawned from
    Ref<BlockModelRef> m_model;       // 0x34
    s32 m_38;                         // 0x38 -1
    s32 m_3C;                         // 0x3C -1
    eastl::vector<Element8, Allocator> m_40;  // 0x40 8-byte elements
    s32 m_50;                         // 0x50
    Owned* m_54;                      // 0x54 shut down and deleted by the destructor
    u32 m_58;                         // 0x58 (byte written by Init)
    BlockRender* m_5C;                // 0x5C render object (show/hide)
    Owned* m_60;                      // 0x60
    u8 m_64;                          // 0x64
    s32 m_68;                         // 0x68
    Owned* m_6C;                      // 0x6C deleted first by the destructor
    u8 m_70;                          // 0x70
    s32 m_74;                         // 0x74 11
    s32 m_78;                         // 0x78
    s32 m_7C;                         // 0x7C 11
    RefPtr<BlockData> m_ownData;      // 0x80 private copy of the BlockData, made on change
    s32 m_84;                         // 0x84 -1
    f32 m_88;                         // 0x88 1.0 (Spawn: 0.1)
    f32 m_8C;                         // 0x8C 0.0 (Spawn: 1.1)
    f32 m_90;                         // 0x90 0.0 (Spawn: 15.0)
    BlockMotion m_A0;                 // 0xA0 (0.8, -0.5, 0.1)
    BlockMotion2 m_D0;                // 0xD0
    BlockWord m_100;                  // 0x100
    s32 m_104;                        // 0x104
    // 0x108-0x10F: tail padding, reused by MobileBlock

    Block();
    virtual ~Block();

    static Block* CreateBlock(u32 subtype);
    static Block* Spawn(const Ref<BlockData>& data, void* arg, bool spawnDefaults);
    virtual void Init(Ref<BlockData> data, void* arg);  // +0xB0 0x8015F2BC
    virtual void SetVisible(bool visible);
    virtual Vector4 GetSize() const;
    virtual f32 GetMass() const;
    virtual Quat GetOrientation() const;
    virtual Vector4 GetPosition() const;
    virtual bool IsInWorld() const;
    virtual Vector4 GetLinearVelocity() const;
    virtual Vector4 GetDisplayPosition() const;
    virtual void* GetCollidable() const;
    virtual void SetPosition(const Vector4& p);
    virtual void SetLinearVelocity(const Vector4& v);
    virtual void SetOrientation(const Quat& q);
    virtual void Hide();
    virtual void Show();
    virtual bool HasFlag(u32 mask);
    virtual u32 GetSubtype();
    virtual bool Trigger(const Vector4& pos, int source);
    virtual bool Update(f32 dt);
    virtual bool OnTrigger(const Vector4& pos, int source);

    virtual void AddToHavokWorld(hkWorld* w);
    virtual void RemoveFromHavokWorld(hkWorld* w);

    bool CanMove();                          // 0x8015F0C8
    bool IsGlass();                          // 0x8015F130 subtype 6
    bool GetProperty(s32 id, f32* out);      // 0x8015F164 archetype property
    void UpdateModel();                      // 0x8015FD48
    bool IsConstrained();                    // 0x801603A0 constrain_x/y/z flags
    void ShutdownPhysics();     // 0x8015F088
    void DestroyRender();       // 0x8015FCF0
    void ClearConstraints();    // 0x80161048
};

// MobileBlock (0x120 bytes, vtable 0x805843E0): subtypes 0, 3, 6, 7, 8.
struct MobileBlock : Block {
    u8 m_108;     // 0x108 1
    u8 m_109;     // 0x109
    u8 m_10A;     // 0x10A
    s32 m_10C;    // 0x10C
    f32 m_110;    // 0x110 0.0
    f32 m_114;    // 0x114 1e37
    MobileBlock();
    virtual ~MobileBlock();
    virtual bool ConsumeNew();
    virtual void vf84();
    virtual void vf98();
    virtual void RemoveFromHavokWorld(hkWorld* w);
    virtual void Init(Ref<BlockData> data, void* arg);
    virtual bool IsFragile();
    virtual f32 GetTypeParam();
    virtual bool Update(f32 dt);
    virtual bool IsActivated();  // +0xEC, new in MobileBlock
};

struct FloatPhysics;
void FloatPhysics_Release(FloatPhysics* p);  // 0x8008BCAC

// FloatBlock (0x120 bytes, vtable 0x805841D8): subtype 9.
struct FloatBlock : MobileBlock {
    FloatPhysics* m_118;  // 0x118 released by the destructor
    FloatBlock();
    virtual ~FloatBlock();
    virtual bool Trigger(const Vector4& pos, int source);
    virtual void vf98();
    virtual void RemoveFromHavokWorld(hkWorld* w);
};

// GoalBlock (0x120 bytes, vtable 0x80582930): subtype 2.
struct GoalBlock : MobileBlock {
    bool m_118;  // 0x118 activated (lit)
    GoalBlock();
    virtual ~GoalBlock();
    virtual void Activate();
    virtual void Deactivate();
    virtual bool IsActivated();
};

// VanishBlock (0x130 bytes, vtable 0x805842EC): subtype 4.
struct VanishBlock : MobileBlock {
    f32 m_118;            // 0x118 1.0
    s32 m_11C;            // 0x11C
    s32 m_120;            // 0x120
    f32 m_124;            // 0x124 0.0
    RefPtr<BlockData> m_128;  // 0x128
    u8 m_12C;             // 0x12C
    VanishBlock();
    virtual ~VanishBlock();
};

// FireworkBlock (0x130 bytes, vtable 0x805840E8): subtype 11.
struct FireworkBlock : MobileBlock {
    u8 m_118;       // 0x118
    f32 m_11C;      // 0x11C 0.0
    f32 m_120;      // 0x120 0.0
    Owned* m_124;   // 0x124 shut down and deleted by the destructor
    FireworkBlock();
    virtual ~FireworkBlock();
};

}  // namespace PQRS


#endif  // BB_BLOCKS_ARCHETYPE_ONLY
#endif
