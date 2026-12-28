// ThrowProjectileTool (balls and bombs) and its strength tracker, 0x80158E2C-0x8015A97C.
#include "tools.h"

// --- callees in other systems ---
struct ToolEventTime {
    u32 m_0;
    ToolEventTime();  // 0x800BA334
};
struct ToolEvents {
    void OnPress(void* who);                                       // 0x8012A9A4
    void OnFire(void* who, int kind, const ToolEventTime& when);   // 0x8012AA04
};
ToolEvents* GetToolEvents();                                       // 0x800C150C

struct OwnerInfo;
OwnerInfo* GetOwnerInfo(ToolOwner* owner);                         // 0x800C2FD8

class Level {
public:
    bool IsThrowLimited(OwnerInfo* who);                           // 0x800EE014
    bool IsMultiplayer();                                          // 0x800C33E0
    void OnWeakThrow(OwnerInfo* who);                              // 0x800EE30C
};

struct Audio {
    bool IsPlaying(void* player);                                  // 0x8000AC60
    void SetParam(SoundId id, void* player, float value);         // 0x8000ABEC
    u32 Lookup(const char* name);                                  // 0x8000A2F0
    void Play(SoundId id, void* player, float volume, int a, int b);  // 0x8000AAF0
};
Audio* GetAudio();                                                 // 0x8000B268

struct Hud {
    void Refresh();                                                // 0x800C5E7C
};
Hud* GetHud();                                                     // 0x80020860


typedef eastl::vector<Vector4, PQRS::Allocator> AccelList;
struct Motion {
    AccelList* GetAccel();                                         // 0x8000CE60
    void* GetGyro();                                               // 0x8000CAB0
    void* GetPointer();                                            // 0x8000CC88
};
Motion* GetMotion(Controller* c);                                  // 0x8000D128
Motion* GetMotionAlt(Controller* c);                               // 0x800CA368
void BuildThrowSamples(ThrowSampleList* out, AccelList* accel, void* pointer, void* gyro);  // 0x80158BA0

struct Shot {
    int m_pad[0x11];
    int m_kind;        // 0x44
    int GetKind();     // 0x80159918
};

struct Registry {
    char m_data[0x20];
    void Touch();      // 0x800FA1A0
};
extern Registry g_throwToolRegistry;   // 0x805F9B00
extern float g_firedCooldown;          // 0x805E1AA4 (0.3 s)

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define CLAMP(x, lo, hi) ((x) > (hi) ? (hi) : ((x) < (lo) ? (lo) : (x)))

// 0x80158E2C
ThrowProjectileTool::ThrowProjectileTool(InputHub* hub, int index, ToolOwner* owner, ToolData* data)
    : ProjectileTool(hub, index, owner, data), m_tracker(0.15f), m_locked(false), m_grade(-1), m_flags(0), m_effect(4), m_30C(0),
      m_firedTimer(0, 0) {
    m_processor = new ("PQRS::Game::ProjectileTool::ThrowProcessor::HeapMem") ThrowProcessor();
    g_throwToolRegistry.Touch();
}

// 0x80158EE0
ThrowStrengthTracker::~ThrowStrengthTracker() {}

// 0x80158F7C
ThrowStrengthTracker::ThrowStrengthTracker(float alpha)
    : m_ratio(0.0f), m_peak(0.0f), m_clamped(0.0f), m_divisor(1.0f),
      m_history(s_zero, s_zero2, alpha, 0.0f) {}

// 0x80158FFC
ThrowProjectileTool::~ThrowProjectileTool() {
    delete m_processor;
    m_processor = 0;
}

// 0x80159090
void ThrowProjectileTool::FeedSamples() {
    ThrowSampleList samples;
    void* gyro;
    Motion* motion = GetMotion(m_owner->GetController());
    AccelList* accel = motion->GetAccel();
    gyro = motion->GetGyro();
    BuildThrowSamples(&samples, accel, motion->GetPointer(), gyro);
    m_processor->Feed(samples, GetThrowParams()->GetSwing());
}

// 0x80159234
const SwingParams* ThrowParams::GetSwing() const { return &m_swing; }

// 0x80159238 (dtk sizes this with the next function, which it tail-calls)
ThrowParams* ThrowProjectileTool::GetThrowParams() { return m_toolData->GetThrowParams(); }

// 0x801592C4
void ThrowProjectileTool::Update() {
    ProjectileTool::Update();
    if (m_recentlyFired) {
        m_firedTimer.Update();
        if (m_firedTimer.IsDone())
            m_recentlyFired = false;
    }
}

// 0x8015931C
void ThrowProjectileTool::PostUpdate() {
    ProjectileTool::PostUpdate();
    if (m_flags & 1) {
        if (!m_launcher->IsBusy())
            ClearFlags(1);
    }
}

// 0x801595D0
void ThrowStrengthTracker::Reset() {
    m_ratio = 0.0f;
    m_clamped = 0.0f;
    m_divisor = 1.0f;
    m_history.Clear();
    m_peak = 0.0f;
}

// 0x8015962C
void ThrowProjectileTool::vfB0() {
    if (m_enabled) {
        float volume = 0.1f;
        void* player = GetPlayer();
        GetSounds()->m_charge.Play(player, volume);
    }
}

// 0x8015969C
void ThrowProjectileTool::OnActivateHeld(float) {
    const SwingParams* swing = GetThrowParams()->GetSwing();
    FeedSamples();
    SwingState* state = m_processor->GetPreviousState();
    ThrowProcessor* result = m_processor->GetResult();
    if (state->GetPhase() == 2) {
        m_tracker.Set(0.0f, swing->maxThrowStrength, swing->clampMinPercent, swing->clampMaxPercent);
    } else {
        m_tracker.Update(state->GetStrength(), swing->maxThrowStrength, swing->clampMinPercent,
                         swing->clampMaxPercent, true);
    }
    m_tracker.Record(result);
    UpdateEffect();
}

// 0x80159768
int SwingState::GetPhase() { return m_phase; }

// 0x80159770
ThrowProcessor* ThrowProcessor::GetResult() { return this; }

// 0x80159774
SwingState* ThrowProcessor::GetPreviousState() { return &m_previous; }

// 0x8015977C
float ThrowProjectileTool::GetThrowSpeed() {
    const FireParams* fire = GetThrowParams()->GetFire();
    float pct = m_tracker.GetPercent();
    float speed = MAX(pct, fire->minPercentLight);
    return speed * fire->strengthScale;
}

// 0x801597DC
const FireParams* ThrowParams::GetFire() const { return &m_fire; }

enum ThrowGrade { GRADE_LIGHT, GRADE_MEDIUM, GRADE_HEAVY, GRADE_PERFECT };

// 0x801597E4
int ThrowProjectileTool::GetGrade() {
    const FireParams* fire = GetThrowParams()->GetFire();
    float pct = m_tracker.GetPercent();
    ThrowGrade grade;
    if (pct >= fire->percentPerfect)
        grade = GRADE_PERFECT;
    else if (pct >= fire->percentHeavy)
        grade = GRADE_HEAVY;
    else if (pct >= fire->percentMed)
        grade = GRADE_MEDIUM;
    else
        grade = GRADE_LIGHT;
    return grade;
}

// 0x80159874
void ThrowProjectileTool::OnFired(Shot* shot) {
    if (shot) {
        GetToolEvents()->OnFire(GetOwnerInfo(GetOwner()), shot->GetKind(), ToolEventTime());
        m_recentlyFired = true;
        m_firedTimer.Start(g_firedCooldown);
        m_effect = shot->GetKind();
        m_fireAim = m_aim;
    }
}

// 0x80159918
int Shot::GetKind() { return m_kind; }

// 0x80159920
void ThrowProjectileTool::OnActivateReleased(bool cancel, float f) {
    if (m_flags != 0) {
        if (m_flags & 1)
            vf60();
        ClearFlags(3);
        ProjectileTool::OnActivateReleased(cancel, f);
        return;
    }
    FeedSamples();
    const SwingParams* swing = GetThrowParams()->GetSwing();
    GetPlayer();
    Controller* controller = m_owner->GetController();
    controller->StopRumble();
    m_tracker.Update(m_processor->GetPreviousState()->GetStrength(), swing->maxThrowStrength,
                     swing->clampMinPercent, swing->clampMaxPercent, false);
    bool fire = true;
    bool valid = m_processor->IsValidThrow(swing);
    m_processor->Reset(true);
    if (IsBlocked())
        fire = false;
    bool allowed = fire;
    if (!valid)
        fire = false;
    if (!cancel && fire) {
        const FireParams* params = GetThrowParams()->GetFire();
        if (m_tracker.GetPercent() > params->minPercentToFire) {
            float speed = GetThrowSpeed();
            const RumbleParams* rumble = GetThrowParams()->GetRumble();
            float extra = rumble->secondsPerPercent * m_tracker.GetPercent();
            controller->Rumble(rumble->minSeconds + extra);
            if (m_projectiles[0]->IsLaunchable()) {
                if (GetLevel()->IsThrowLimited(GetOwnerInfo(GetOwner())) && m_charges > 0)
                    SetFlags(3);
            }
            int grade = GetGrade();
            m_grade = grade;
            if (!m_locked)
                OnFired(FireFree(speed, 0.0f, 0, grade));
            else
                FireAtTarget(speed, 0.0f, 0, grade);
        } else {
            fire = false;
        }
    }
    if (!cancel && allowed && !fire)
        GetLevel()->OnWeakThrow(GetOwnerInfo(GetOwner()));
    m_tracker.Reset();
    ProjectileTool::OnActivateReleased(cancel, f);
}

// 0x80159BC0
const RumbleParams* ThrowParams::GetRumble() const { return &m_rumble; }

// 0x80159EC8
void ThrowProjectileTool::UpdateEffect() {
    void* player = GetPlayer();
    if (GetAudio()->IsPlaying(player)) {
        AccelList* accel = GetMotionAlt(m_owner->GetController())->GetAccel();
        if (accel->size() != 0) {
            float level = Length(&(*accel)[0]) / 3.4f;
            float smoothed = m_tracker.GetSmoothed();
            level = MAX(level, smoothed);
            level = level < 1.0f ? level : 1.0f;
            GetAudio()->SetParam(GetSounds()->m_charge.m_id, player, level);
        }
    }
}

// 0x80159FB4
float ThrowStrengthTracker::GetSmoothed() { return m_history.Average(); }

// 0x8015A420
void ThrowProjectileTool::Reset() {
    ProjectileTool::Reset();
    m_firedTimer.Reset();
    m_effect = 4;
}

// 0x8015A50C
void ThrowProjectileTool::ClearPending(u32 id) {
    if (id == m_30C)
        m_30C = 0;
}

// 0x8015A524
void ThrowStrengthTracker::Update(float raw, float max, float lo, float hi, bool peak) {
    if (raw != 0.0f) {
        m_ratio = raw / max;
        m_divisor = hi;
        if (peak) {
            m_peak = MAX(m_peak, m_ratio);
            m_history.Push(m_ratio);
        }
        float p = m_peak;
        m_clamped = CLAMP(MAX(p, m_ratio), lo, hi);
    }
}

// 0x8015A674
void ThrowStrengthTracker::Set(float raw, float max, float lo, float hi) {
    m_ratio = raw / max;
    m_divisor = hi;
    m_clamped = CLAMP(raw, lo, hi);
}

// 0x8015A6A8
float ThrowStrengthTracker::GetPercent() {
    float pct = m_clamped / m_divisor;
    return CLAMP(pct, 0.0f, 1.0f);
}

// 0x8015A6D4
void ThrowStrengthTracker::Record(ThrowProcessor*) {}

// 0x8015A6D8
void ThrowProjectileTool::SetLob() {}

// 0x8015A6DC
int ThrowProjectileTool::GetMode() {
    if (m_flags & 1)
        return 4;
    return ProjectileTool::GetMode();
}

// 0x8015A6F8
bool ThrowProjectileTool::IsIdle() {
    if (m_flags & 1)
        return false;
    return ProjectileTool::IsIdle();
}

// 0x8015A740
void ThrowProjectileTool::vfA8() { ProjectileTool::vfA8(); }


// 0x8015A744
void ThrowProjectileTool::RefuseUse(bool keepFlags) {
    if (!keepFlags)
        ClearFlags(3);
    if (!m_charging) {
        // The original copies the 17 bytes one at a time; this copies words (49%).
        char name[] = "throw_failed_16k";
        SoundId id(GetAudio()->Lookup(name));
        GetAudio()->Play(id, GetPlayer(), 1.0f, 0, 0);
    }
}

// 0x8015A868
void ThrowProjectileTool::SetFlags(u32 mask) {
    if ((mask & m_flags) != mask) {
        m_flags |= mask;
        GetHud()->Refresh();
    }
}

// 0x8015A8A4
void ThrowProjectileTool::ClearFlags(u32 mask) {
    if (m_flags & mask) {
        bool restore = false;
        if ((m_flags & 1) && (mask & 1))
            restore = true;
        m_flags &= ~mask;
        if (restore) {
            m_flags |= 4;
            CanUse(GetOwnerInfo(GetOwner()));
            m_flags &= ~4;
        }
        GetHud()->Refresh();
    }
}

// 0x8015A944
bool ThrowProjectileTool::CanUse(void* who) {
    if (m_flags & 1)
        return true;
    return ProjectileTool::CanUse(who);
}

// 0x8015A960
void ThrowProjectileTool::UpdateBusy() {
    if (m_flags & 4) {
        m_busy = false;
        return;
    }
    ProjectileTool::UpdateBusy();
}

// 0x800F9A18 (outside the tool block; read by the tutorial)
int ThrowProjectileTool::GetLastGrade() const { return m_grade; }

// Template instantiations used above: History<float, 6> (0x80158F3C dtor, 0x80158FD0 ctor,
// 0x8015961C Clear, 0x80159FBC Average, 0x8015A070 Next, 0x8015A614 Push) and the sample
// vector (0x80159140, 0x801591A8, 0x80159230, 0x80159248, 0x80159278) come from tools.h.

// --- OnActivatePressed and its helpers ---
struct Pickable {
    virtual void pk08();
    virtual void pk0C();
    virtual void pk10();
    virtual void pk14();
    virtual bool HasTag(int tag, int a, int b);   // +0x18
};
struct PlayerSlot;
struct Team;
PlayerSlot* FindPlayer(Hud* hud, int id);       // 0x800C4968
Team* GetTeam(PlayerSlot* p);                   // 0x800B3710
int GetTeamColor(Team* t);                      // 0x800E5C54
int GetLauncherOwner(ProjectileOwner* l);          // 0x800BE730

namespace VFX {
struct EffectParams {
    char m_data[0x40];
    EffectParams(void* def, const Vector4& pos, int a, int color);   // 0x800CE1D8
};
struct Effect {
    char m_data[0x90];
    Effect();                                   // 0x800B90AC
    void Init(const EffectParams& p);           // 0x800B8B9C
};
struct EffectList {
    char m_data[0x20];
    void Add(Effect* e, u32 flags);             // 0x800B9284
};
}  // namespace VFX
extern void* g_lockEffectDef;                   // 0x805E40C4
extern VFX::EffectList g_effects;               // 0x805F09B0

// 0x80159370
void ThrowProjectileTool::OnActivatePressed(float dt) {
    if (m_charges == 0) {
        RefuseUse(true);
        return;
    }
    Tool::OnActivatePressed(dt);
    if (m_flags & 1) {
        vf5C();
        return;
    }
    GetToolEvents()->OnPress(GetOwnerInfo(GetOwner()));
    m_tracker.Reset();
    m_owner->GetController();
    Vector4 normal;
    Vector4 pos = Vector4::Zero();
    Pickable* hit = PickTarget(&pos, &normal);
    if (hit && (hit->HasTag(2, -1, 0) || hit->HasTag(4, -1, 0) || hit->HasTag(1, -1, 0))) {
        m_target = pos;
        m_locked = true;
        int color;
        if (GetLevel()->IsMultiplayer())
            color = GetTeamColor(GetTeam(FindPlayer(GetHud(), GetLauncherOwner(m_launcher))));
        else
            color = 0xFF;
        m_fireAim = m_aim;
        VFX::EffectParams params(g_lockEffectDef, GetLockPosition(), 0, color);
        VFX::Effect* effect =
            new ("PQRS::ThrowProjectileTool::OnActivatePressed::Effect::HeapMem") VFX::Effect();
        effect->Init(params);
        g_effects.Add(effect, 0x300000);
    } else {
        m_target = pos;
        m_locked = false;
    }
    SetLocked(m_locked);
    m_processor->Reset(true);
    FeedSamples();
}
