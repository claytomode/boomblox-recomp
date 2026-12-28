// PQRS::Core::IO::Value, the tagged value of the data format, and Key (the property name).
#include "levels.h"

namespace PQRS {
namespace Core {
namespace IO {

// 0x80036FC4
Value::Value() : m_type(0) {}

// 0x80036FD0
Value::Value(const Value& o) {
    m_type = o.m_type;
    if (o.IsNarrow()) {
        CopyNarrow(o);
    } else if (o.IsWide()) {
        CopyWide(o);
    } else {
        m_data.raw = o.m_data.raw;
    }
}

// 0x8003705C is Raw12's implicit copy assignment, emitted out of line (-inline off).

// 0x80037078
bool Value::IsWide() const { return m_type == 11 || m_type == 10; }

// 0x80037098
bool Value::IsNarrow() const { return (u32)(m_type - 6) <= 3; }

// 0x800370BC
Value::~Value() { Clear(); }

// 0x800374A4
void Value::CopyNarrow(const Value& o) {
    if (o.IsHeapNarrow()) {
        m_data.heap = o.m_data.heap;
        AddRef();
    } else {
        strcpy(m_data.inl, o.m_data.inl);
    }
}

// 0x80037508
void Value::CopyWide(const Value& o) {
    if (o.IsHeapWide()) {
        m_data.heap = o.m_data.heap;
        AddRef();
    } else {
        wcscpy(m_data.winl, o.m_data.winl);
    }
}

// 0x8003756C
void Value::Clear() {
    if (IsNarrow() || IsWide()) {
        Release();
    }
}

// 0x800375B8
bool Value::IsHeapNarrow() const { return m_type == 6 || m_type == 7; }

// 0x800375D8
bool Value::IsHeapWide() const { return m_type == 11; }

// 0x800375EC
u16 Value::GetNarrowRefs() { return (u16)((m_data.bytes[0] << 8) | m_data.bytes[1]); }

// 0x80037600
u16 Value::GetWideRefs() { return m_data.refs[0]; }

// 0x8003760C
void Value::SetNarrowRefs(u16 n) {
    m_data.bytes[0] = n >> 8;
    m_data.bytes[1] = n;
}

// 0x80037624
void Value::SetWideRefs(u16 n) { m_data.refs[0] = n; }

// 0x80037630
void Value::AddRef() {
    if (IsHeapNarrow()) {
        SetNarrowRefs(GetNarrowRefs() + 1);
    } else if (IsHeapWide()) {
        SetWideRefs(GetWideRefs() + 1);
    }
}

// 0x800376A8
bool Value::IsHeapWide() { return m_type == 11; }

// 0x800376BC
bool Value::IsHeapNarrow() { return m_type == 6 || m_type == 7; }

// 0x800376DC
void Value::Release() {
    if (IsHeapNarrow()) {
        u16 n = GetNarrowRefs() - 1;
        SetNarrowRefs(n);
        if (n == 0) {
            FreeTagged(m_data.heap);
            m_data.heap = 0;
        }
    } else if (IsHeapWide()) {
        u16 n = GetWideRefs() - 1;
        SetWideRefs(n);
        if (n == 0) {
            FreeTagged(m_data.heap);
            m_data.heap = 0;
        }
    }
}

// 0x80037398
s32 Value::SetNarrow(const char* s, s32 type) {
    if (strlen(s) + 1 < 12) {
        strcpy(m_data.inl, s);
        s32 small = 9;
        if (type == 6) {
            small = 8;
        }
        type = small;
    } else {
        m_data.heap = AllocNarrow(s, 0, 0);
    }
    return type;
}

// 0x80037424
s32 Value::SetWide(const wchar_t* s, s32 type) {
    if (wcslen(s) + 1 < 6) {
        wcscpy(m_data.winl, s);
        type = 10;
    } else {
        m_data.wheap = AllocWide(s, 0, 0);
    }
    return type;
}

// 0x8001C954
void Value::Reset() {
    Clear();
    m_type = 0;
}

// 0x8001C908
void Value::operator=(const char* s) {
    Reset();
    m_type = SetNarrow(s, 6);
}

// 0x8001C8C4
Value ToValue(const char* s) {
    Value v;
    v = s;
    return v;
}

// 0x8001C508
StringPtr::StringPtr(eastl::string* p) : m_p(p) {}

// 0x8001C424
StringPtr::~StringPtr() { delete m_p; }

// 0x80035C18
void StringPtr::Reset(eastl::string* p) {
    if (m_p != p) {
        delete m_p;
        m_p = p;
    }
}

// 0x80036A2C
eastl::string* StringPtr::Get() const { return m_p; }

// 0x80036A34
eastl::string* StringPtr::Peek() const { return m_p; }

}  // namespace IO
}  // namespace Core
}  // namespace PQRS

// 0x80035C68
Key::Key(const char* name) : m_value(PQRS::Core::IO::ToValue(name)), m_str(0) {}

// 0x8001C868
Key::Key() : m_value(PQRS::Core::IO::ToValue("")), m_str(0) {}

// 0x8001C4CC
Key::Key(const Key& o) : m_value(o.m_value), m_str(0) {}

// 0x8001C3BC
Key::~Key() {}
