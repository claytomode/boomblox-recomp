// PQRS::Block virtual methods: physics body accessors, visibility and flags.
#include "blocks.h"

namespace PQRS {

// 0x801603BC (+0x14)
void Block::SetVisible(bool visible) {
    if (m_5C) {
        m_5C->SetVisible(visible);
    }
}

// 0x80160D24 (+0x24): the size of the placed block, from its BlockData.
Vector4 Block::GetSize() const {
    return Vector4(m_data.Get()->m_size);
}

// 0x801607B4 (+0x28)
f32 Block::GetMass() const {
    return m_body->getMass();
}

// 0x801607BC (+0x38)
Vector4 Block::GetPosition() const {
    return Vector4(m_body->getPosition());
}

// 0x801607F8 (+0x2C)
Quat Block::GetOrientation() const {
    return Quat(m_body->getTransform().getRotation());
}

// 0x80160838 (+0x54)
Vector4 Block::GetLinearVelocity() const {
    return Vector4(m_body->getLinearVelocity());
}

// 0x80160874 (+0x58): a position the world overrides for this entity, else the base's.
Vector4 Block::GetDisplayPosition() const {
    const Vector4* p = GetWorld()->FindDisplayPosition(this);
    if (p) {
        return *p;
    }
    return WorldEnt::GetDisplayPosition();
}

// 0x801608F0 (+0x50)
bool Block::IsInWorld() const {
    // Best 87.5%: the original loads m_body one instruction later (scheduling).
    if (m_body) {
        return m_body->getWorld() != 0;
    }
    return false;
}

// 0x80160930 (+0x5C)
void* Block::GetCollidable() const {
    return m_body->getCollidable();
}

// 0x80160768 (+0x60)
void Block::SetPosition(const Vector4& p) {
    hkVector4 v(p);
    m_body->setPosition(v);
}

// 0x80160984 (+0x64)
void Block::SetLinearVelocity(const Vector4& v) {
    hkVector4 hv(v);
    m_body->setLinearVelocity(hv);
}

// 0x80160938 (+0x68)
void Block::SetOrientation(const Quat& q) {
    hkQuaternion hq(q);
    m_body->setRotation(hq);
}

// 0x801605FC (+0x9C)
void Block::Hide() {
    if (m_5C) {
        m_5C->Hide();
    }
}

// 0x80160610 (+0xA0)
void Block::Show() {
    if (m_5C && !HasFlag(0x1000)) {
        m_5C->SetVisible(true);
    }
}

// 0x800E9324 (+0xCC)
bool Block::HasFlag(u32 mask) {
    return m_data.Get()->HasFlag(mask);
}

// 0x801602F4 (+0xE4)
bool Block::Update(f32 dt) {
    return false;
}

// 0x801612A4 (+0xE8)
bool Block::OnTrigger(const Vector4& pos, int source) {
    return false;
}

// 0x8015F0C8: false while owned but disabled; otherwise anything but a plain Block.
bool Block::CanMove() {
    if (HasOwner() && !IsEnabled()) {
        return false;
    }
    return m_data.Get()->m_subtype != 1;
}

// 0x8015F130
bool Block::IsGlass() {
    return m_data.Get()->m_subtype == 6;
}

// 0x8015F164
bool Block::GetProperty(s32 id, f32* out) {
    return m_data.Get()->GetProperty(id, out);
}

// 0x8015FD48
void Block::UpdateModel() {
    m_model = LookupBlockModel(this);
}

// 0x801603A0
bool Block::IsConstrained() {
    return HasFlag(0x70000);
}

// 0x8016066C (+0xA8)
void Block::AddToHavokWorld(hkWorld* w) {
    w->addEntity(m_body, 1);
    if (!HasFlag(0x1000)) {
        m_5C->SetVisible(true);
    }
    if (IsConstrained()) {
        g_axisConstraints.Add(this, w);
    }
}

// 0x80160700 (+0xAC)
void Block::RemoveFromHavokWorld(hkWorld* w) {
    if (IsConstrained()) {
        g_axisConstraints.Remove(this, w);
    }
    w->removeEntity(m_body);
    m_5C->Hide();
}

// 0x801611EC (+0x74): hit or set off at pos. switch_rock_to_gold (0x400) blocks switch
// to their alternate model; the subclass decides the rest (OnTrigger).
bool Block::Trigger(const Vector4& pos, int source) {
    if (IsDead()) {
        return true;
    }
    WorldEnt::Trigger(pos, source);
    if (HasFlag(0x400)) {
        RebuildModel(true);
    }
    return OnTrigger(pos, source);
}

}  // namespace PQRS
