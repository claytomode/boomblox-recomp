// MobileBlock, GoalBlock and FloatBlock virtual methods.
#include "blocks.h"

namespace PQRS {

// 0x80162A40 (+0xB0): the fuse (m_114) starts disarmed.
void MobileBlock::Init(Ref<BlockData> data, void* arg) {
    Block::Init(data, arg);
    m_114 = 1e37f;
}

// 0x80162AA0 (+0xAC)
void MobileBlock::RemoveFromHavokWorld(hkWorld* w) {
    if (m_14) {
        m_18->vf84();
        m_14 = 0;
    }
    Block::RemoveFromHavokWorld(w);
}

// 0x80162B08 (+0xE4): counts the fuse down; at zero the block triggers where it is.
// Clears m_10A every frame.
bool MobileBlock::Update(f32 dt) {
    if (m_114 < 1e37f) {
        m_114 = m_114 - dt;
        if (m_114 < 0.0f) {
            Trigger(GetPosition(), 0);
        }
    }
    m_10A = 0;
    return false;
}

// 0x80162BA4 (+0x78): true once, the first time it is asked.
bool MobileBlock::ConsumeNew() {
    if (m_108) {
        m_108 = 0;
        return true;
    }
    return false;
}

// 0x80164A2C (+0x84)
void MobileBlock::vf84() {
    WorldEnt::vf84();
}

// 0x80164A30 (+0xDC)
bool MobileBlock::IsFragile() {
    return m_data.Get()->m_subtype == 6;
}

// 0x8019DDC8 (+0xEC; shared by every MobileBlock class but GoalBlock)
bool MobileBlock::IsActivated() {
    return false;
}

// 0x801628CC (+0xD4): lights the goal; the block gets a private copy of its BlockData
// with grab_by_mii (0x4000) set.
void GoalBlock::Activate() {
    if (!m_ownData) {
        BlockData* data = new ("PQRS::Block::BlockData::HeapMem") BlockData(*m_data);
        m_ownData = data;
        m_ownData.Get()->SetFlag(0x4000);
        m_ownData.Get()->Release();
    }
    RebuildModel(true);
    m_118 = 1;
}

// 0x80162998 (+0xD8)
void GoalBlock::Deactivate() {
    RebuildModel(false);
    m_118 = 0;
}

// 0x801A0344 (+0xEC)
bool GoalBlock::IsActivated() {
    return m_118;
}

// 0x801624FC (+0x74): float blocks ignore triggers.
bool FloatBlock::Trigger(const Vector4& pos, int source) {
    return false;
}

// 0x80162504 (+0x98)
void FloatBlock::vf98() {
    MobileBlock::vf98();
}

// 0x801624F8 (+0xAC)
void FloatBlock::RemoveFromHavokWorld(hkWorld* w) {
    MobileBlock::RemoveFromHavokWorld(w);
}

}  // namespace PQRS
