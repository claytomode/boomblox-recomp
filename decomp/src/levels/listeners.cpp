// PQRS::Core::IO::GroupLoader and its typed property listeners (names from the
// allocation tags "PQRS::Core::IO::GroupLoader::<Name>::HeapMem").
#include "levels.h"

namespace PQRS {
namespace Core {
namespace IO {

// ---- typed access on Value ----

// 0x80035CC0
bool Value::IsString() const { return m_type == 6 || m_type == 8; }

// 0x80035DF8
bool Value::AsBool() const { return m_data.b; }

// 0x80035E00
bool Value::IsBool() const { return m_type == 1; }

// 0x80035F80
bool Value::IsColor() const { return m_type == 5; }

// 0x80035EEC
Color Value::AsColor() const {
    return IsColor() ? Color(m_data.u) : Color(Vector4(m_data.f[0], m_data.f[1], m_data.f[2], 1.0f));
}

// 0x80036060
f32 Value::AsFloat() const {
    if (IsInt()) {
        return (f32)AsInt();
    }
    return AsFloatRaw();
}

// 0x800360C4
f32 Value::AsFloatRaw() const { return m_data.f[0]; }

// 0x800360CC
s32 Value::AsInt() const { return m_data.i; }

// 0x800360D4
bool Value::IsInt() const { return m_type == 2; }

// 0x800360E8
bool Value::IsNumber() const { return IsInt() || IsFloat(); }

// 0x80036140
bool Value::IsFloat() const { return m_type == 3; }

// 0x800364C8
const wchar_t* Value::AsWString() const { return WStringData(); }

// 0x800364CC
const wchar_t* Value::WStringData() const {
    if (IsHeapWide()) {
        return m_data.wheap + 1;
    }
    return m_data.winl;
}

// 0x80036510
bool Value::IsWideText() const { return m_type == 11 || m_type == 10; }

// 0x80036618
Vector4 Value::AsVec3() const { return Vector4(m_data.f[0], m_data.f[1], m_data.f[2]); }

// 0x80036628
bool Value::IsVec3() const { return m_type == 4; }

// ---- listeners ----

// 0x80034A60
PropertyListener::~PropertyListener() {}

// 0x80034834
GroupListener::~GroupListener() {}

// 0x80034DD8
void* ListenerPool::Alloc() { return m_pool.Allocate(8, 0); }

// 0x80041B9C
void ListenerPool::Free(void* p) { m_pool.Free(p, 8); }

#define BB_POOL_OPS(NAME)                                                        \
    void* NAME::operator new(unsigned long, const char*) { return g_listenerPool.Alloc(); } \
    void NAME::operator delete(void* p) { g_listenerPool.Free(p); }              \
    NAME::~NAME() {}

BB_POOL_OPS(GroupLoaderGroupListener)
BB_POOL_OPS(BoolPropertyListener)
BB_POOL_OPS(ColorPropertyListener)
BB_POOL_OPS(FloatPropertyListener)
BB_POOL_OPS(ScalarIntPropertyListener)
BB_POOL_OPS(WStringPropertyListener)
BB_POOL_OPS(StringPropertyListener)
BB_POOL_OPS(Vec3PropertyListener)
BB_POOL_OPS(RotationPropertyListener)
BB_POOL_OPS(StringHashPropertyListener)

// 0x80035D2C
BoolPropertyListener::BoolPropertyListener(bool* field) : m_field(field) {}

// 0x80035D78
bool BoolPropertyListener::OnProperty(Property* p) {
    if (p->GetValue()->IsBool()) {
        *m_field = p->GetValue()->AsBool();
        return true;
    }
    return false;
}

// 0x80035E14
ColorPropertyListener::ColorPropertyListener(Color* field) : m_field(field) {}

// 0x80035E60
bool ColorPropertyListener::OnProperty(Property* p) {
    if (p->GetValue()->IsColor()) {
        *m_field = p->GetValue()->AsColor();
        return true;
    }
    return false;
}

// 0x80035F94
FloatPropertyListener::FloatPropertyListener(f32* field) : m_field(field) {}

// 0x80035FE0
bool FloatPropertyListener::OnProperty(Property* p) {
    if (p->GetValue()->IsNumber()) {
        *m_field = p->GetValue()->AsFloat();
        return true;
    }
    return false;
}

// 0x80036154
ScalarIntPropertyListener::ScalarIntPropertyListener(s32* field) : m_field(field) {}

// 0x800361A0
bool ScalarIntPropertyListener::OnProperty(Property* p) {
    if (p->GetValue()->IsNumber()) {
        *m_field = (s32)p->GetValue()->AsFloat();
        return true;
    }
    return false;
}

// 0x800362AC
StringPropertyListener::StringPropertyListener(eastl::string* field) : m_field(field) {}

// 0x800362F8
bool StringPropertyListener::OnProperty(Property* p) {
    if (p->GetValue()->IsString()) {
        *m_field = p->GetValue()->AsCString();
        return true;
    }
    return false;
}

// 0x8003637C
WStringPropertyListener::WStringPropertyListener(eastl::wstring* field) : m_field(field) {}

// 0x800363C8
bool WStringPropertyListener::OnProperty(Property* p) {
    if (p->GetValue()->IsWideText()) {
        *m_field = p->GetValue()->AsWString();
        return true;
    }
    return false;
}

// 0x80036530
Vec3PropertyListener::Vec3PropertyListener(Vector4* field) : m_field(field) {}

// 0x8003657C
bool Vec3PropertyListener::OnProperty(Property* p) {
    if (p->GetValue()->IsVec3()) {
        *m_field = p->GetValue()->AsVec3();
        return true;
    }
    return false;
}

// 0x8003663C
RotationPropertyListener::RotationPropertyListener(Quat* field) : m_field(field) {}

// 0x80036688: the value is in degrees
bool RotationPropertyListener::OnProperty(Property* p) {
    if (p->GetValue()->IsVec3()) {
        m_field->Set(EulerToQuat(DegToRad(p->GetValue()->AsVec3())));
        return true;
    }
    return false;
}

// 0x800367A4
StringHashPropertyListener::StringHashPropertyListener(u32* field) : m_field(field) {}

// 0x800367F0: an int is taken as the hash itself
bool StringHashPropertyListener::OnProperty(Property* p) {
    if (p->GetValue()->IsInt()) {
        *m_field = p->GetValue()->AsInt();
        return true;
    }
    if (p->GetValue()->IsString()) {
        *m_field = HashString(p->GetValue()->AsCString(), 0);
        return true;
    }
    return false;
}

// 0x800368C0
GroupLoaderGroupListener::GroupLoaderGroupListener(GroupLoader* loader) : m_loader(loader) {}

// 0x8003691C
bool GroupLoaderGroupListener::OnGroup(Group* g) { return m_loader->Load(g); }

// ---- registering listeners ----

// 0x80034C24
PropEntry::PropEntry(const Key& k, PropertyListener* const& l) : first(k), second(l) {}

// 0x80034BCC
PropEntry::~PropEntry() {}

// 0x80034D14
GroupEntry::GroupEntry(const Key& k, GroupListener* const& l) : first(k), second(l) {}

// 0x80034CBC
GroupEntry::~GroupEntry() {}

// 0x80034B78
void GroupLoader::AddPropertyListener(const Key& key, PropertyListener* l) {
    m_props.insert(PropEntry(key, l));
}

// 0x80034C68
void GroupLoader::AddGroupListener(const Key& key, GroupListener* l) {
    m_groups.insert(GroupEntry(key, l));
}

// 0x80034D58
void GroupLoader::AddGroup(const Key& key, GroupLoader* loader) {
    AddGroupListener(key, new ("PQRS::Core::IO::GroupLoader::GroupLoaderGroupListener::HeapMem")
                              GroupLoaderGroupListener(loader));
}

// 0x80034DE4
void GroupLoader::AddBool(const Key& key, bool* field) {
    AddPropertyListener(key, new ("PQRS::Core::IO::GroupLoader::BoolPropertyListener::HeapMem")
                                 BoolPropertyListener(field));
}

// 0x80034E64
void GroupLoader::AddColor(const Key& key, Color* field) {
    AddPropertyListener(key, new ("PQRS::Core::IO::GroupLoader::ColorPropertyListener::HeapMem")
                                 ColorPropertyListener(field));
}

// 0x80034EE4
void GroupLoader::AddFloat(const Key& key, f32* field) {
    AddPropertyListener(key, new ("PQRS::Core::IO::GroupLoader::FloatPropertyListener::HeapMem")
                                 FloatPropertyListener(field));
}

// 0x80034F64
void GroupLoader::AddScalarInt(const Key& key, s32* field) {
    AddPropertyListener(key, new ("PQRS::Core::IO::GroupLoader::ScalarIntPropertyListener::HeapMem")
                                 ScalarIntPropertyListener(field));
}

// 0x80034FE4
void GroupLoader::AddWString(const Key& key, eastl::wstring* field) {
    AddPropertyListener(key, new ("PQRS::Core::IO::GroupLoader::WStringPropertyListener::HeapMem")
                                 WStringPropertyListener(field));
}

// 0x80035064
void GroupLoader::AddString(const Key& key, eastl::string* field) {
    AddPropertyListener(key, new ("PQRS::Core::IO::GroupLoader::StringPropertyListener::HeapMem")
                                 StringPropertyListener(field));
}

// 0x800350E4
void GroupLoader::AddVec3(const Key& key, Vector4* field) {
    AddPropertyListener(key, new ("PQRS::Core::IO::GroupLoader::Vec3PropertyListener::HeapMem")
                                 Vec3PropertyListener(field));
}

// 0x80035164
void GroupLoader::AddRotation(const Key& key, Quat* field) {
    AddPropertyListener(key, new ("PQRS::Core::IO::GroupLoader::RotationPropertyListener::HeapMem")
                                 RotationPropertyListener(field));
}

// 0x800351E4
void GroupLoader::AddStringHash(const Key& key, u32* field) {
    AddPropertyListener(key, new ("PQRS::Core::IO::GroupLoader::StringHashPropertyListener::HeapMem")
                                 StringHashPropertyListener(field));
}

}  // namespace IO
}  // namespace Core
}  // namespace PQRS

namespace eastl {
// 0x8003644C
void wstring::operator=(const wchar_t* s) { assign(s, s + WStrLen(s)); }

// 0x8003649C
s32 WStrLen(const wchar_t* s) {
    const wchar_t* p = s;
    while (*p != 0) {
        p++;
    }
    return p - s;
}
}  // namespace eastl
