// PQRS::BlockArchetype: flags, the property table and the reader's listeners.
#define BB_BLOCKS_ARCHETYPE_ONLY
#include "levels.h"
#include "blocks.h"

namespace PQRS {

// 0x80103228
void BlockArchetype::SetFlag(u32 mask) {
    m_flags |= mask;
}

// 0x80103238
bool BlockArchetype::HasFlag(u32 mask) {
    return (m_flags & mask) != 0;
}

// 0x80103250
void BlockArchetype::ClearFlag(u32 mask) {
    m_flags &= ~mask;
}

// 0x80103260: the value stored under a property id; 0 and false when absent.
bool BlockArchetype::GetProperty(s32 id, f32* out) {
    PropertyPair* it = m_properties.find(id);
    if (it != m_properties.end()) {
        *out = it->second;
        return true;
    }
    *out = 0.0f;
    return false;
}

// 0x80103634
void BlockArchetype::SetProperty(s32 id, f32 value) {
    m_properties.insert(PropertyPair(id, value));
}

// 0x80103F54
BlockFlagPropertyListener* BlockFlagPropertyListener::Create(BlockArchetype* a, u32 mask) {
    return new ("PQRS::BlockArchetype::Load::BlockFlagPropertyListener::HeapMem")
        BlockFlagPropertyListener(a, mask);
}

// 0x80103FAC
BlockFlagPropertyListener::BlockFlagPropertyListener(BlockArchetype* a, u32 mask)
    : m_archetype(a), m_mask(mask) {}

// 0x80104008
BlockPropertyPropertyListener* BlockPropertyPropertyListener::Create(BlockArchetype* a, s32 id) {
    return new ("PQRS::BlockArchetype::Load::BlockPropertyPropertyListener::HeapMem")
        BlockPropertyPropertyListener(a, id);
}

// 0x80104060
BlockPropertyPropertyListener::BlockPropertyPropertyListener(BlockArchetype* a, s32 id)
    : m_archetype(a), m_id(id) {}

// 0x8019E86C: a boolean property sets or clears the listener's flag bit.
bool BlockFlagPropertyListener::OnProperty(Core::IO::Property* p) {
    if (p->GetValue()->IsBool()) {
        if (p->GetValue()->AsBool()) {
            m_archetype->SetFlag(m_mask);
        } else {
            m_archetype->ClearFlag(m_mask);
        }
        return true;
    }
    return false;
}

// 0x8019E908: a numeric property is stored under the listener's id.
bool BlockPropertyPropertyListener::OnProperty(Core::IO::Property* p) {
    if (p->GetValue()->IsNumber()) {
        m_archetype->SetProperty(m_id, p->GetValue()->AsFloat());
        return true;
    }
    return false;
}

}  // namespace PQRS
