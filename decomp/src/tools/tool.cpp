// Tool, the base of every player tool (vtable 0x80584E68), 0x8015AE90-0x8015C254.
#include "tools.h"

void* GetPlayerOf(Controller* c);   // 0x8002A438
struct Motion;
Motion* GetMotion(Controller* c);   // 0x8000D128
void* GetPointerOf(Motion* m);      // 0x8000CA20
struct BlockerSource;
BlockerSource* GetBlockerSource(Tool* t);   // 0x801516D0
void* GetBlockerOf(BlockerSource* s);       // 0x800E5E00

// 0x8014E9D4
ToolOwner* Tool::GetOwner() { return m_owner; }

// 0x8015AD38
void Tool::ThunkA0() { vfA0(); }

// 0x8015AD48
void Tool::Thunk9C() { vf9C(); }

// 0x8015AE80
void Tool::Thunk98() { vf98(); }

// 0x8015AE90
Tool::~Tool() {
    if (m_enabled)
        OnActivateReleased(true, 0.0f);
}

// 0x8015B35C
int Tool::vf94() { return 0; }

// 0x8015B364
bool Tool::IsEngaged() { return m_recentlyFired || (m_27C && m_enabled); }

// 0x8015B80C
void Tool::Thunk58(float dt) { vf58(dt); }

// 0x8015B81C
void Tool::Thunk74() { vf74(); }

// 0x8015B82C
void Tool::vf74() {}

// 0x8015B830
void Tool::Thunk70() { vf70(); }

// 0x8015B840
void Tool::vf70() {}

// 0x8015B844
void Tool::Thunk6C() { vf6C(); }

// 0x8015B854
void Tool::vf6C() {}

// 0x8015B858
void Tool::Thunk68() { vf68(); }

// 0x8015B868
void Tool::vf68() {}

// 0x8015B86C
void Tool::ReleaseThunk(float f) { OnActivateReleased(false, f); }

// 0x8015B880
void Tool::HeldThunk(float dt) { OnActivateHeld(dt); }

// 0x8015B9B8
void Tool::PressThunk(float dt) { OnActivatePressed(dt); }

// 0x8015B9C8
void Tool::Cancel() { OnActivateReleased(true, 0.0f); }

// 0x8015B9E0
void Tool::vf48() {
    vf84();
    m_cursor.Refresh();
}

// 0x8015BA20
void Tool::SetAim(const Vector4& aim) { m_aim = aim; }

// 0x8015BB84
bool Tool::IsIdle() { return true; }

// 0x8015BB8C
void* Tool::GetPointer() { return GetPointerOf(GetMotion(m_owner->GetController())); }

// 0x8015BBB8
void Tool::OnActivateReleased(bool, float) {
    m_enabled = false;
    if (m_hub)
        m_hub->Unregister(this, 0x200D);
}

// 0x8015BBE0
void Tool::OnActivateHeld(float dt) {
    if (!m_enabled)
        vf58(dt);
}

// 0x8015C130
void* Tool::GetBlocker() { return GetBlockerOf(GetBlockerSource(this)); }

// 0x8015C220
void* Tool::GetPlayer() {
    if (m_owner)
        return GetPlayerOf(m_owner->GetController());
    return 0;
}
