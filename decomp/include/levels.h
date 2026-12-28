// Level loading for the Boom Blox decomp (RBKE69 rev 0): the PQRS::Core::IO data reader
// (values, keys, groups, the group loader and its typed property listeners) and the
// LevelData readers. See decomp/notes/levels.md for what is verified.
#ifndef BB_LEVELS_H
#define BB_LEVELS_H

#include "common.h"

extern "C" {
unsigned long strlen(const char* s);                      // 0x80486364
char* strcpy(char* d, const char* s);
int strcmp(const char* a, const char* b);                 // 0x8048F33C                     // 0x8048F1C0
unsigned long wcslen(const wchar_t* s);                   // 0x80493810
wchar_t* wcscpy(wchar_t* d, const wchar_t* s);            // 0x8049382C
}

void* AllocTagged(unsigned long size, const char* tag);  // 0x802E89FC
void FreeTagged(void* p);                                 // 0x802E8790

namespace PQRS {
// The EASTL allocator the game uses (named by the blocks system, blocks.h).
struct Allocator {
    u32 m_0;
    Allocator(const char* name);                     // 0x80009F24
    void* allocate(unsigned long n, int flags);       // 0x8000D694
    void deallocate(void* p, unsigned long n);       // 0x80009E54
};
}  // namespace PQRS

// The game's four-float vector (named Vector4 by the tools and blocks systems).
struct Vector4 {
    f32 x, y, z, w;
    Vector4();                                  // 0x80008E98 (empty)
    Vector4(f32 x, f32 y, f32 z);               // 0x80008E14 (w = 0)
    Vector4(f32 x, f32 y, f32 z, f32 w);        // 0x80009088
    Vector4(const Vector4& o);                  // 0x80009100
    Vector4& operator=(const Vector4& o);       // 0x80008CCC
    void SetZero();                             // 0x80018A78
} __attribute__((aligned(16)));

struct Color {
    u32 m_rgba;
    Color(u32 rgba);                         // 0x8000F4A4
    Color(const Vector4& v);                    // 0x80017D4C
    Color(const Color& o);                   // 0x800158CC
    Color& operator=(const Color& o);        // 0x80014024
};

struct Quat {
    f32 x, y, z, w;
    void Set(Quat q);                        // 0x800170AC
} __attribute__((aligned(16)));

// Case-insensitive string hash, stopping at `end` (0x802A17D8).
u32 HashString(const char* s, char end);

namespace eastl {
struct wstring {
    wchar_t* mpBegin;
    wchar_t* mpEnd;
    wchar_t* mpCapacity;
    u32 mAllocator;
    void assign(const wchar_t* first, const wchar_t* last);  // 0x8004B8E0
    void operator=(const wchar_t* s);                         // 0x8003644C
};
s32 WStrLen(const wchar_t* s);  // 0x8003649C
// eastl::basic_string<char>; only its destructor is called from here (0x8000A610).
struct string {
    char* mpBegin;     // 0x00
    char* mpEnd;       // 0x04
    char* mpCapacity;  // 0x08
    u32 mAllocator;    // 0x0C
    string(const char* s, const PQRS::Allocator& a);  // 0x8000A6D8
    string(const string& o);  // 0x8001D04C
    ~string();
    string& operator=(const char* s);   // 0x80013FD4
};
}  // namespace eastl

namespace PQRS {
namespace Core {
namespace IO {

// A tagged value of the text/binary data format (0x10 bytes). The type word at +0
// selects the payload. Types seen in this code [V]:
//   6, 7   narrow string on the heap (+4 points to [u16 refcount, big-endian bytes][chars])
//   8, 9   narrow string stored inline at +4 (up to 11 chars), made from 6 and 7
//   10     wide string stored inline (up to 5 wchar_t)
//   11     wide string on the heap (+4 points to [u16 refcount][wchar_t...])
// Other types keep their 12-byte payload as is (numbers, vectors) [I].
struct Raw12 {
    u32 w[3];
};

struct Value {
    s32 m_type;  // 0x00
    union {
        char inl[12];
        wchar_t winl[6];
        char* heap;
        wchar_t* wheap;
        u8* bytes;
        u16* refs;
        Raw12 raw;
        bool b;
        s32 i;
        u32 u;
        f32 f[3];
    } m_data;    // 0x04

    Value();
    Value(const Value& o);
    ~Value();
    void operator=(const char* s);
    bool IsNarrow() const;
    bool IsWide() const;
    bool IsHeapNarrow() const;
    bool IsHeapWide() const;
    bool IsHeapNarrow();
    bool IsHeapWide();
    u16 GetNarrowRefs();
    u16 GetWideRefs();
    void SetNarrowRefs(u16 n);
    void SetWideRefs(u16 n);
    void AddRef();
    void Release();
    void Clear();
    void Reset();
    void CopyNarrow(const Value& o);
    void CopyWide(const Value& o);
    s32 SetNarrow(const char* s, s32 type);
    s32 SetWide(const wchar_t* s, s32 type);

    // typed access, as the property listeners use it
    bool IsBool() const;              // type 1
    bool AsBool() const;
    bool IsInt() const;               // type 2
    bool IsFloat() const;             // type 3
    bool IsNumber() const;            // int or float
    s32 AsInt() const;
    f32 AsFloatRaw() const;
    f32 AsFloat() const;              // converts an int
    bool IsVec3() const;              // type 4: three floats at +4
    Vector4 AsVec3() const;
    bool IsColor() const;             // type 5: packed colour at +4
    Color AsColor() const;
    bool IsString() const;            // type 6 or 8
    const char* AsCString() const;
    const char* CStringData() const;
    bool IsWideText() const;          // a second copy of IsWide (0x80036510)
    const wchar_t* AsWString() const;
    const wchar_t* WStringData() const;
};

Value ToValue(const char* s);
char* AllocNarrow(const char* s, s32 start, s32 len);
wchar_t* AllocWide(const wchar_t* s, s32 start, s32 len);

// An owning pointer to an eastl::string (one word).
struct StringPtr {
    eastl::string* m_p;  // 0x00
    StringPtr(eastl::string* p);
    ~StringPtr();
    void Reset(eastl::string* p);
    eastl::string* Get() const;
    eastl::string* Peek() const;
};

}  // namespace IO
}  // namespace Core
}  // namespace PQRS

// A property name (0x14 bytes): the key under which a field is registered with a group
// reader. Built at startup by static initializers (docs/blocks.md). The binary calls the
// lazily built string at +0x10 "PQRS::Core::IO::Name::string" [V string], so the real
// class is probably PQRS::Core::IO::Name [I]; "Key" is the repo's name.
struct Key {
    PQRS::Core::IO::Value m_value;  // 0x00 the name as a Value (narrow string)
    PQRS::Core::IO::StringPtr m_str;  // 0x10 built on demand by GetString, not copied
    Key();
    Key(const char* name);
    Key(const Key& o);
    ~Key();
    eastl::string* GetString();
    bool operator==(const Key& o) const;  // compares the names with strcmp
};

namespace PQRS {
namespace Core {
namespace IO {

struct Group;
struct Property;
struct GroupLoader;
struct Value;

// A node of a parsed data file: a group (`name ... end`) or a property (`key = value`).
// Base vtable 0x805705C0; Group 0x80570518; Property 0x80570580 [V].
struct Node {
    virtual ~Node();                          // +0x08
    virtual Node* Clone();                    // +0x0C
    virtual bool IsEmpty();                   // +0x10
    virtual bool IsProperty();                // +0x14 (Property: 1)
    virtual bool Is18();                      // +0x18 (0 for all three)
    virtual bool IsGroup();                   // +0x1C (Group: 1)
    virtual Group* AsGroup();                 // +0x20 (Group: this)
    virtual const Group* AsGroup() const;     // +0x24 (Group: this)
    virtual Property* AsProperty();           // +0x28 (Property: this)
    virtual const Property* AsProperty() const;  // +0x2C (Property: this)
    virtual void* As30();                     // +0x30
    virtual void* As34();                     // +0x34
    Key m_name;     // 0x04
    Node* m_18;     // 0x18
    Node* m_1C;     // 0x1C
    Key* GetName();  // 0x800333F4
    Node* Next();    // 0x80033918 (+0x1C)
};

struct Group : Node {
    Node* m_firstChild;  // 0x20
    Node* FirstChild();                       // 0x80034318
    s32 ChildCount();                         // 0x80033710
    Node* GetChild(s32 i);                    // 0x80033794
    Node* FindChild(const Key& name, s32 n);  // 0x80033894 (a node that is no group when absent [I])
    s32 FindChildIndex(const Key& name, s32 start);  // 0x800339BC (-1 when absent)
    Property* FindProperty(const Key& name, s32 n);  // 0x80033A50 (a null property when absent [I])
    Value* GetValue(const Key& name, s32 n);         // 0x80033BA0: FindProperty(...)->GetValue()
};

struct Property : Node {
    Value m_value;                            // 0x20
    virtual Value* GetValue();                // +0x38 (0x80033BD0)
    virtual void SetValue(const Value& v);    // +0x3C (0x800399E0)
};

// Pool of fixed-size blocks: a free list, then the allocator.
struct FixedPool {
    void* m_free;          // 0x00
    Allocator m_alloc;     // 0x04
    u8* m_begin;           // 0x08
    u8* m_end;             // 0x0C
    u32 m_size;            // 0x10
    void* Allocate(unsigned long n, int flags);  // 0x8001C528
    void Free(void* p, unsigned long n);         // 0x800331F8 (n unused)
};

// The pool the property and group listeners come from (0x805EB198); 8-byte blocks.
struct ListenerPool {
    FixedPool m_pool;
    void* Alloc();
    void Free(void* p);
};
extern ListenerPool g_listenerPool;

// Receives one property of a group and stores it into a field.
struct PropertyListener {
    virtual ~PropertyListener();
    virtual bool OnProperty(Property* p) = 0;
};

// Receives one child group.
struct GroupListener {
    virtual ~GroupListener();
    virtual bool OnGroup(Group* g) = 0;
};

#define BB_LISTENER(NAME, FIELD)                                   \
    struct NAME : PropertyListener {                               \
        FIELD* m_field;                                            \
        NAME(FIELD* field);                                        \
        virtual ~NAME();                                           \
        virtual bool OnProperty(Property* p);                      \
        static void* operator new(unsigned long n, const char* tag); \
        static void operator delete(void* p);                      \
    };

BB_LISTENER(BoolPropertyListener, bool)
BB_LISTENER(ColorPropertyListener, Color)
BB_LISTENER(FloatPropertyListener, f32)
BB_LISTENER(ScalarIntPropertyListener, s32)
BB_LISTENER(WStringPropertyListener, eastl::wstring)
BB_LISTENER(StringPropertyListener, eastl::string)
BB_LISTENER(Vec3PropertyListener, Vector4)
BB_LISTENER(RotationPropertyListener, Quat)
BB_LISTENER(StringHashPropertyListener, u32)
#undef BB_LISTENER

struct GroupLoaderGroupListener : GroupListener {
    GroupLoader* m_loader;
    GroupLoaderGroupListener(GroupLoader* loader);
    virtual ~GroupLoaderGroupListener();
    virtual bool OnGroup(Group* g);
    static void* operator new(unsigned long n, const char* tag);
    static void operator delete(void* p);
};

// hash_map<Key, PropertyListener*> and hash_map<Key, GroupListener*> entries.
struct PropEntry {
    Key first;
    PropertyListener* second;
    PropEntry(const Key& k, PropertyListener* const& l);
    ~PropEntry();
};
struct GroupEntry {
    Key first;
    GroupListener* second;
    GroupEntry(const Key& k, GroupListener* const& l);
    ~GroupEntry();
};
// The two hash maps of a GroupLoader are EASTL hash_maps keyed by Key (FNV-1a of the
// name, bucket = hash % bucket count). They are modelled here as plain structs; the member
// functions are the template instantiations the game emits.
struct PropNode {
    PropEntry value;   // 0x00
    PropNode* next;    // 0x18
};
struct GroupNode {
    GroupEntry value;  // 0x00
    GroupNode* next;   // 0x18
};

struct PropIterBase {
    PropNode* mpNode;     // 0x00
    PropNode** mpBucket;  // 0x04
    PropIterBase(PropNode* n, PropNode** b);
    void increment();
    void increment_bucket();
};
struct PropIter : PropIterBase {
    PropIter(PropNode** b);
    PropIter(PropNode* n, PropNode** b);
    PropIter(const PropIter& o);
    PropEntry& operator*() const;
    PropIter& operator++();
};
struct PropConstIter : PropIterBase {
    PropConstIter(const PropIter& o);
    const PropEntry& operator*() const;
};
bool operator!=(const PropIterBase& a, const PropIterBase& b);

struct GroupIterBase {
    GroupNode* mpNode;
    GroupNode** mpBucket;
    GroupIterBase(GroupNode* n, GroupNode** b);
    void increment();
    void increment_bucket();
};
struct GroupIter : GroupIterBase {
    GroupIter(GroupNode** b);
    GroupIter(GroupNode* n, GroupNode** b);
    GroupIter(const GroupIter& o);
    GroupEntry& operator*() const;
    GroupIter& operator++();
};
bool operator!=(const GroupIterBase& a, const GroupIterBase& b);

// Hash functors (empty).
struct CStrHash {
    u32 operator()(const char* p) const;      // FNV-1a
};
struct KeyHash {
    u32 operator()(Key k) const;
};
struct KeyEqual {
    bool operator()(const Key& a, const Key& b) const;
};
struct ModRangeHash {
    u32 operator()(u32 h, u32 n) const;
};
struct PropUseFirst {
    const Key& operator()(const PropEntry& e) const;
};
struct GroupUseFirst {
    const Key& operator()(const GroupEntry& e) const;
};

struct InsertResult {
    PropIter it;
    bool inserted;
};
struct GroupInsertResult {
    GroupIter it;
    bool inserted;
};

struct PropMap {
    PropUseFirst m_extract;  // 0x00
    KeyEqual m_equal;        // 0x01
    KeyHash m_hash;          // 0x02
    ModRangeHash m_range;    // 0x03
    PropNode** m_buckets;    // 0x04
    u32 m_bucketCount;       // 0x08
    u32 m_size;              // 0x0C
    f32 m_maxLoad;           // 0x10 rehash policy [I]
    f32 m_growth;            // 0x14
    u32 m_nextResize;        // 0x18
    Allocator m_alloc;       // 0x1C
    ~PropMap();
    bool empty() const;
    PropIter begin();
    PropIter end();
    PropIter find(const Key& k);
    u32 get_hash_code(const Key& k) const;
    u32 bucket_index(const Key& k, u32 h, u32 n) const;
    PropNode* DoFindNode(PropNode* n, const Key& k, u32 h) const;
    bool compare(const Key& k, u32 h, PropNode* n) const;
    void clear();
    void DoFreeNodes(PropNode** b, u32 n);      // 0x8004C2E0
    void DoFreeBuckets(PropNode** b, u32 n);
    InsertResult insert(const PropEntry& e);   // 0x8004C400
};
struct PropHashMap : PropMap {
    ~PropHashMap();
};

struct GroupMap {
    GroupUseFirst m_extract;
    KeyEqual m_equal;
    KeyHash m_hash;
    ModRangeHash m_range;
    GroupNode** m_buckets;
    u32 m_bucketCount;
    u32 m_size;
    f32 m_maxLoad;
    f32 m_growth;
    u32 m_nextResize;
    Allocator m_alloc;
    ~GroupMap();
    bool empty() const;
    GroupIter begin();
    GroupIter end();
    GroupIter find(const Key& k);
    u32 get_hash_code(const Key& k) const;
    u32 bucket_index(const Key& k, u32 h, u32 n) const;
    GroupNode* DoFindNode(GroupNode* n, const Key& k, u32 h) const;
    bool compare(const Key& k, u32 h, GroupNode* n) const;
    void clear();
    void DoFreeNodes(GroupNode** b, u32 n);     // 0x8004C528
    void DoFreeBuckets(GroupNode** b, u32 n);
    GroupInsertResult insert(const GroupEntry& e);  // 0x8004C648
};
struct GroupHashMap : GroupMap {
    ~GroupHashMap();
};

void DeleteListeners(PropIter first, PropIter last);
void DeleteListeners(GroupIter first, GroupIter last);

// Reads a group: each property goes to the listener registered under its key, each child
// group to the group listener under its name (strings: PQRS::Core::IO::GroupLoader).
struct GroupLoader {
    PropHashMap m_props;     // 0x00 property key -> listener
    GroupHashMap m_groups;   // 0x20 group name -> listener
    ~GroupLoader();
    bool HandleProperty(Node* n, bool& ok);
    bool HandleGroup(Node* n, bool& ok);
    void AddPropertyListener(const Key& key, PropertyListener* l);
    void AddGroupListener(const Key& key, GroupListener* l);
    void AddGroup(const Key& key, GroupLoader* loader);
    void AddBool(const Key& key, bool* field);
    void AddColor(const Key& key, Color* field);
    void AddFloat(const Key& key, f32* field);
    void AddScalarInt(const Key& key, s32* field);
    void AddWString(const Key& key, eastl::wstring* field);
    void AddString(const Key& key, eastl::string* field);
    void AddVec3(const Key& key, Vector4* field);
    void AddRotation(const Key& key, Quat* field);
    void AddStringHash(const Key& key, u32* field);
    bool Load(Group* g);   // 0x800359C8
};

Quat EulerToQuat(const Vector4& radians);  // 0x800227FC
Vector4 DegToRad(const Vector4& degrees);     // 0x8003675C

}  // namespace IO
}  // namespace Core
}  // namespace PQRS

// ---------------------------------------------------------------------------------------
// Level data (strings: "PQRS::Data::LevelData::<Type>::HeapMem")

// Placement new, out of line (0x8000A5E8).
void* operator new(unsigned long, void* p);

// The reference-counted base of the level data records (blocks.h has the same).
struct RefCounted {
    virtual ~RefCounted();  // 0x8001329C
    s32 m_refCount;         // 0x04, starts at 1
    void AddRef();          // 0x80013328
    void Release();         // 0x8001326C: --m_refCount == 0 -> virtual delete
};

// A smart pointer to a RefCounted record (the same template as blocks.h).
template <class T>
struct Ref {
    T* m_p;  // 0x00
    Ref(T* p, bool addRef);
    Ref(const Ref& o);
    ~Ref();
    Ref& operator=(T* p);
    void Swap(Ref& o);
    void AddRef();
    void Release();
    T* Get() const;
    bool IsValid() const;
};

template <class T>
Ref<T>::Ref(T* p, bool addRef) : m_p(p) {
    if (addRef) {
        AddRef();
    }
}
template <class T>
Ref<T>::Ref(const Ref& o) : m_p(o.m_p) {
    AddRef();
}
template <class T>
Ref<T>::~Ref() {
    Release();
}
template <class T>
Ref<T>& Ref<T>::operator=(T* p) {
    Ref(p, true).Swap(*this);
    return *this;
}
template <class T>
void Ref<T>::Swap(Ref& o) {
    T* p = m_p;
    m_p = o.m_p;
    o.m_p = p;
}
template <class T>
void Ref<T>::AddRef() {
    if (m_p) {
        m_p->AddRef();
    }
}
template <class T>
void Ref<T>::Release() {
    if (m_p) {
        m_p->Release();
    }
}
template <class T>
T* Ref<T>::Get() const {
    return m_p;
}
template <class T>
bool Ref<T>::IsValid() const {
    return m_p != 0;
}

namespace eastl {
template <class T, class A>
struct VectorBase {
    T* mpBegin;     // 0x00
    T* mpEnd;       // 0x04
    T* mpCapacity;  // 0x08
    A mAllocator;   // 0x0C
    VectorBase();
};
template <class T, class A>
VectorBase<T, A>::VectorBase() : mpBegin(0), mpEnd(0), mpCapacity(0), mAllocator("EASTL vector") {}

template <class T, class A>
struct vector : VectorBase<T, A> {
    vector();
    void push_back(const T& v);
    void DoInsertValue(T* pos, const T& v);
};
template <class T, class A>
vector<T, A>::vector() : VectorBase<T, A>() {}
template <class T, class A>
void vector<T, A>::push_back(const T& v) {
    if (this->mpEnd < this->mpCapacity) {
        ::new (this->mpEnd++) T(v);
    } else {
        DoInsertValue(this->mpEnd, v);
    }
}
struct true_type {};
}  // namespace eastl

// A second smart-pointer template; the blocks system names its BlockData instance
// RefPtr<PQRS::BlockData> (0x8008B7C4 ctor, 0x80046524 dtor, 0x80096988 Get).
template <class T>
struct RefPtr {
    T* m_p;  // 0x00
    RefPtr(T* p, bool addRef);
    RefPtr(const RefPtr& o);
    ~RefPtr();
    T* Get() const;
};

namespace PQRS {
namespace Data {
struct LevelFile;
}
// Opaque view; blocks/archetype.cpp sets BB_BLOCKS_ARCHETYPE_ONLY and gets the full
// layout (same size, same members) from blocks.h instead.
#ifndef BB_BLOCKS_ARCHETYPE_ONLY
struct BlockArchetype {  // full layout in blocks.h
    u8 m_0[0x3C];
    void Load(Data::LevelFile* file, Core::IO::Group* g);  // 0x801040BC
    BlockArchetype();  // 0x8006A888
};
#else
struct BlockArchetype;
#endif
// A placed block record (0x80 bytes): BlockArchetype fields, then position (+0x40),
// orientation (+0x50), half size (+0x60) and the archetype ref (+0x74) (docs/levels.md).
struct BlockData : RefCounted {
    u8 m_8[0x78];
    BlockData();  // 0x8006A768
};
}  // namespace PQRS

namespace PQRS {
namespace Data {

using Core::IO::Group;
using Core::IO::Node;
using Core::IO::Property;
using Core::IO::Value;

struct LevelHeader {
    u8 m_0[0xD0];
    s32 m_variant;          // 0xD0 which game_level group to use, from 0
    s32 GetVariant() const;  // 0x801129F0
};

struct LevelData;

// name -> archetype entry of a file's `def` groups (eastl::pair<const string, RefPtr>).
struct ArchetypeEntry {
    eastl::string first;              // 0x00
    RefPtr<BlockArchetype> second;    // 0x10
    ArchetypeEntry(const eastl::string& k, const RefPtr<BlockArchetype>& v);  // 0x80112D34
};
struct ArchetypeInsertResult {  // pair<iterator, bool>; non-POD, so returned in memory
    void* node;     // 0x00
    bool inserted;  // 0x04
    ArchetypeInsertResult(const ArchetypeInsertResult& o);
};
// eastl::hash_map<string, RefPtr<BlockArchetype>> (0x1C bytes) [I: only ctor/insert seen]
struct ArchetypeMap {
    u8 m_0[0x1C];
    ArchetypeMap(const Allocator& a);  // 0x800561D4
    ArchetypeInsertResult insert(const ArchetypeEntry& e);  // 0x80112D08
    ArchetypeInsertResult DoInsertValue(const ArchetypeEntry& e, eastl::true_type unique);  // 0x8018F708
};

// One .lvl file being read (0x801129F8): header, archetypes by name, levels.
struct LevelFile {
    LevelHeader* m_header;                       // 0x00
    ArchetypeMap m_archetypes;                   // 0x04 filled from `def` groups
    eastl::vector<LevelData*, Allocator> m_levels;  // 0x20 one per `level` group
    LevelFile(LevelHeader* header);              // 0x801129F8
    void Load(Group* g);                         // 0x80112AC8
};

struct BlockRefVector {
    RefPtr<BlockData>* mpBegin;
    RefPtr<BlockData>* mpEnd;
    RefPtr<BlockData>* mpCapacity;
    Allocator mAllocator;
    void push_back(const RefPtr<BlockData>& r);  // 0x8006A3D4
};

// BlockData::Load (0x80104554) reads an `ent` group (position, size, orientation).
void LoadBlockData(BlockData* b, LevelFile* file, Group* g);

struct LevelData {
    // nested record types (sizes from their allocations) [V tags]
    struct CameraData : RefCounted {     // 0x70
        u8 m_8[0x68];
        CameraData();                    // 0x801093A0
        void Load(Group* g);             // 0x80109440
    };
    struct PropData : RefCounted {       // 0x80
        u8 m_8[0x78];
        PropData();                      // 0x8006A030
        void Load(Group* g);             // 0x8011B040
    };
    struct LightData : RefCounted {      // 0x40
        u8 m_8[0x38];
        LightData();                     // 0x8005AFEC
        void Load(Group* g);             // 0x80116128
    };
    struct ColorWheelData : RefCounted { // 0x90
        u8 m_8[0x88];
        ColorWheelData();                // 0x80109888
        void Load(Group* g);             // 0x80109A6C
    };
    struct EntPosData : RefCounted {     // 0x30
        u8 m_8[0x28];
        EntPosData();                    // 0x80069370
        void Load(Group* g);             // 0x8010DE94
    };
    struct MiiData : RefCounted {        // 0xB0
        u8 m_8[0xA8];
        MiiData();                       // 0x80069B2C
        void Load(LevelFile* file, Group* g);  // 0x8011960C
    };
    struct BuildZoneData : RefCounted {  // 0x24
        u8 m_8[0x1C];
        BuildZoneData();                 // 0x80109010
        virtual void Unk0C();
        virtual void Load(LevelFile* file, Group* g);  // vtable +0x10
    };
    struct GoalVolumeData : RefCounted { // 0x50
        u8 m_8[0x48];
        GoalVolumeData();                // 0x8010E188
        virtual void Unk0C();
        virtual void Load(LevelFile* file, Group* g);  // vtable +0x10
    };
    struct AiData : RefCounted {         // 0x38
        u8 m_8[0x30];
        AiData();                        // 0x80101D4C
        void Load(LevelFile* file, Group* g);  // 0x8010153C
    };
    struct PhaseData : RefCounted {      // 0x8C
        u8 m_8[0x84];
        PhaseData();                     // 0x80063464
        virtual void Unk0C();
        virtual void Load(LevelFile* file, Group* g);  // vtable +0x10
    };
    struct FogData {
        void Load(Group* g);             // 0x8010E018
    };
    struct SpawnMax {
        void Load(Group* g);             // 0x80123F34
    };

    BlockRefVector m_blocks;                                          // 0x00 ent and layout blocks
    BlockRefVector m_previewBlocks;                                   // 0x10 level_preview/ent
    eastl::vector<Ref<BuildZoneData>, Allocator> m_buildZones;         // 0x20 build_zone
    eastl::vector<Ref<MiiData>, Allocator> m_miis;                     // 0x30 mii_data
    u8 m_setupRules[0x10];                                            // 0x40 level_setup_rule (0x801118C0)
    u8 m_medalRules[0x10];                                            // 0x50 award_medal_rule (0x80111974)
    eastl::vector<Ref<GoalVolumeData>, Allocator> m_goalVolumes;       // 0x60 goal_volume
    eastl::vector<Ref<AiData>, Allocator> m_ai;                        // 0x70 ai_data
    eastl::vector<Ref<EntPosData>, Allocator> m_entPos;                // 0x80 ent_pos
    SpawnMax m_spawnMax;                                              // 0x90 spawn_max
    u8 m_94[0x14];
    eastl::vector<Ref<PropData>, Allocator> m_props;                   // 0xA8 prop
    eastl::vector<Ref<LightData>, Allocator> m_lights;                 // 0xB8 light
    eastl::vector<Ref<CameraData>, Allocator> m_cameras;               // 0xC8 story_camera
    FogData m_fog;                                                    // 0xD8 fog
    u8 m_DC[0x14];
    Ref<ColorWheelData> m_colorWheel;                                 // 0xF0 color_wheel
    eastl::vector<Ref<PhaseData>, Allocator> m_phases;                 // 0xF4 phase
    s32 m_initialPhase;                                               // 0x104 global_level/initial_phase
    eastl::string m_victoryMovie;                                     // 0x108 victory_movie/name
    s32 m_viewports;                                                  // 0x118 global_level/viewports
    s32 m_startToolId;                                                // 0x11C global_level/start_tool_id (Load clears it)
    s32 m_miiPenWidth;                                                // 0x120 mii_pen_width
    s32 m_miiPenLength;                                               // 0x124 mii_pen_length
    f32 m_miiPenXOffset;                                              // 0x128 mii_pen_x_offset
    f32 m_miiPenZOffset;                                              // 0x12C mii_pen_z_offset
    u8 m_130;
    u8 m_hasFog;                                                      // 0x131 set when a fog group is read
    u8 m_132[2];
    f32 m_floatHeight;                                                // 0x134 float_height
    u8 m_138[8];
    Vector4 m_worldOffset;                                            // 0x140 world_offset (zeroed by Load; the layout pass writes its half-cell shift here)
    Vector4 m_goalVolumeCenterRef;                                    // 0x150 goal_volume_center_ref
    bool m_disableRules;                                              // 0x160 disable_rules
    f32 m_cheerleaderScale;                                           // 0x164 cheerleader_scale
    s32 m_scoreAudioThreshold;                                        // 0x168 score_audio_threshold
    s32 m_scoreAudioIncrement;                                        // 0x16C score_audio_increment

    void Load(LevelHeader* header, LevelFile* file, Group* g);
    void LoadMii(LevelFile* file, Group* g);
    void LoadBuildZone(LevelFile* file, Group* g);
    void LoadGoalVolume(LevelFile* file, Group* g);
    void LoadAi(LevelFile* file, Group* g);
    void LoadPreview(LevelFile* file, Group* g);
    bool LoadRuleChild(LevelFile* file, Group* g, bool hasGameLevel);  // 0x80111C4C
    void AddSetupRule(const eastl::string& id, LevelFile* file, Group* g);  // 0x801118C0
    void AddMedalRule(const eastl::string& id, LevelFile* file, Group* g);  // 0x80111974
    bool LoadGlobal(Node* n, Group* g);                                // 0x80111EB0
    void LoadGameLevel(LevelHeader* header, LevelFile* file, Group* g);
    void LoadLayout(LevelFile* file, Group* g);                        // 0x801133D0
    LevelData();  // 0x8010F510

    // The layout pass's scratch grid: 101 x 31 x 201 bytes (x, y=layer, z).
    struct LevelGrid {
        u8* m_cells;    // 0x00 cells[x*31*201 + y*201 + z]
        u8 m_scratch;   // 0x04 returned for out-of-range cells
        LevelGrid();    // 0x80113E00
        ~LevelGrid();   // 0x80113D48
        u8* Cell(s32 x, s32 y, s32 z);  // 0x80113DC4
    };
};

}  // namespace Data
}  // namespace PQRS

// Key objects: file-static in the original bulk TU, defined in leveldata.cpp.

#endif
