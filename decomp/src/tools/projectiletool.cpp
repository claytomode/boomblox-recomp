// ProjectileTool (vtable 0x80583DE8): the base of the ball, bomb, hose and hammer tools.
// 0x80156388-0x80157EB0.
#include "tools.h"

ToolOwner* GetOwnerOf(Tool* tool);                  // 0x800BB070 (returns tool+0x44)
struct Hud;
HudThing* GetHudThing(Hud* hud);                    // 0x800C499C
Hud* GetHud();                                      // 0x80020860
struct OwnerInfo;
OwnerInfo* GetOwnerInfo(ToolOwner* owner);          // 0x800C2FD8

// 0x80156388
ProjectileTool::ProjectileTool(InputHub* hub, int index, ToolOwner* owner, ToolData* data)
    : Tool(hub, index, owner, data), m_cooldown(0, 0), m_launcher(0), m_2AC(0), m_2B0(0),
      m_2B4(0.0f) {
    memset(m_projectiles, 0, sizeof(m_projectiles));
}

// 0x801563FC
ProjectileTool::~ProjectileTool() { Shutdown(); }

// 0x8015647C
void ProjectileTool::Init() {
    m_charging = false;
    m_launcher = new ("PQRS::Game::ProjectileTool::ProjectileOwner::HeapMem")
        ProjectileOwner(GetOwnerInfo(GetOwnerOf(this)));
    ProjectileData* data = m_toolData->GetProjectileData();
    m_launcher->Setup(GetHudThing(GetHud()), data->m_20, GetMode(), GetSounds()->m_B0.m_spec, this);
    SpawnProjectiles(data->m_specs, data->m_kind);
}

// 0x80156568
void ProjectileTool::Shutdown() {
    for (int i = 0; i < 4; i++) {
        if (m_projectiles[i]) {
            m_projectiles[i]->Detach();
            delete m_projectiles[i];
            m_projectiles[i] = 0;
        }
    }
    m_launcher->SetHeld(true);
    m_launcher->Release();
    m_launcher = 0;
    if (m_2AC) {
        ((u32*)m_2AC)[0] = 0;
        ((u32*)m_2AC)[1] = 0;
        m_2AC->Release();
        m_2AC = 0;
    }
    if (m_2B0) {
        m_2B0->Release();
        m_2B0 = 0;
    }
    GetSounds()->m_58.Stop(GetPlayer());
    GetSounds()->m_charge.Stop(GetPlayer());
    GetSounds()->m_B0.Stop(GetPlayer());
    if (m_owner)
        m_owner->GetController()->StopRumble();
}

// 0x801566C4
void ProjectileOwner::SetHeld(bool held) { m_held = held; }

// 0x801566CC
void ProjectileTool::Update() {
    Tool::Update();
    m_cooldown.Update();
}

// 0x801567B0
void ProjectileTool::Render() { Tool::Render(); }

// 0x801567B4
void ProjectileTool::SpawnProjectiles(ProjectileSpec* specs, int kind) {
    for (int i = 0; i < 4; i++, specs++) {
        if (m_projectiles[i])
            delete m_projectiles[i];
        if (kind == 0)
            m_projectiles[i] = new ("PQRS::Game::ProjectileTool::Projectile::HeapMem") Projectile();
        else if (kind == 1)
            m_projectiles[i] = new ("PQRS::Game::ProjectileTool::Bomb::HeapMem") Bomb();
        m_projectiles[i]->Setup(specs, GetMode(), m_launcher, 0);
    }
}

// 0x80156AFC
ProjectileData* ProjectileTool::GetProjectileData() { return m_toolData->GetProjectileData(); }

// 0x80156EC0
void ProjectileTool::vfB0() {
    if (m_enabled)
        GetSounds()->m_charge.Play(GetPlayer(), 1.0f);
}

// 0x80156F1C
void ProjectileTool::PlayFireSound() {
    m_2AC = 0;
    if (m_charging)
        GetSounds()->m_58.m_spec.m_emitter.PlayAt(&m_10, 0, 0, &m_2B0, 100.0f);
}

// 0x80156F78
void ProjectileTool::BeginCharge() {
    if (HasCharges())
        m_owner->GetController()->Rumble(1e37f);
    m_charging = true;
    float seconds = GetProjectileData()->m_cooldown;
    m_cooldown.Start(seconds);
    if (GetMode() == 6) {
        Tick(0.0f);
        m_2B4 = 0.0f;
    }
}

// 0x80157008
bool ProjectileTool::HasCharges() { return m_charges > 0; }

// 0x801573CC
void ProjectileTool::ThunkB0() { vfB0(); }

// 0x801574DC
void ProjectileTool::Reset() {
    Tool::Reset();
    m_cooldown.Reset();
}

// 0x801576C4
void ProjectileTool::OnActivateHeld(float dt) {
    if (m_charging) {
        if (m_cooldown.IsDone()) {
            DrawTrajectory(dt);
            float seconds = GetProjectileData()->m_cooldown;
            m_cooldown.Start(seconds);
        }
        if (GetMode() == 6)
            Tick(dt);
    }
}

// 0x801579F8
void ProjectileTool::vf84() {
    Tool::vf84();
    OnActivateReleased(true, 0.0f);
}

// 0x80157A40
void ProjectileTool::OnActivateReleased(bool cancel, float f) {
    Tool::OnActivateReleased(cancel, f);
    ClearTrajectory();
    if (m_charging) {
        m_owner->GetController()->StopRumble();
        m_charging = false;
    }
}

// 0x80157E74
void ProjectileTool::UpdateBusy() { m_busy = !m_cooldown.IsDone(); }

// 0x8015A714
bool ProjectileTool::IsIdle() { return GetProjectileData()->m_08 == 0; }
