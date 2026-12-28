// Player tools and throwing (RBKE69 rev 0): Tool, ProjectileTool, ThrowProjectileTool,
// ThrowProcessor, ThrowStrengthTracker and helpers. Layouts come from the disassembly;
// class and member names are ours unless noted. See decomp/notes/tools.md.
#ifndef BB_TOOLS_H
#define BB_TOOLS_H

#include "common.h"

// ---------------------------------------------------------------------------
// Types owned by other systems that the tool code calls. Opaque here; only the
// methods the tools call are declared.
// ---------------------------------------------------------------------------

// 16-byte vector (x, y, z, w). Its constructors and assignment are real functions.
struct Vector4 {
    float x, y, z, w;
    Vector4();                          // 0x80008E98 (empty)
    Vector4(const Vector4& v);             // 0x80009100
    Vector4& operator=(const Vector4& v);  // 0x80008CCC
    Vector4(float x, float y, float z);  // 0x80008E14
    float GetZ() const;              // 0x80008A80
    float GetX() const;              // 0x80008A70
    float GetY() const;              // 0x80008AB8
    void SetDifference(const Vector4& a, const Vector4& b);   // 0x80008954
    static Vector4 Zero();           // 0x8000CA68
} __attribute__((aligned(16)));

float Length(const Vector4* v);      // 0x80016D54
Vector4 operator*(const Vector4& v, float s);   // 0x80009380

namespace PQRS {
// The game's EASTL allocator. Its constructor is empty and not inlined.
class Allocator {
public:
    Allocator(const char* name);                // 0x80009F24
    void deallocate(void* p, unsigned long n);  // 0x80009E54
};
}  // namespace PQRS

// EASTL 1.0x vector, as instantiated by the game (written from the shape of EASTL).
namespace eastl {
template <typename T, typename Allocator>
struct VectorBase {
    T* mpBegin;             // 0x0
    T* mpEnd;               // 0x4
    T* mpCapacity;          // 0x8
    Allocator mAllocator;   // 0xC
    VectorBase();
    ~VectorBase();
};

template <typename T, typename Allocator>
VectorBase<T, Allocator>::VectorBase()
    : mpBegin(0), mpEnd(0), mpCapacity(0), mAllocator("EASTL vector") {}

template <typename T, typename Allocator>
VectorBase<T, Allocator>::~VectorBase() {
    if (mpBegin)
        mAllocator.deallocate(mpBegin, (mpCapacity - mpBegin) * sizeof(T));
}

template <typename T, typename Allocator>
struct vector : VectorBase<T, Allocator> {
    vector();
    ~vector();
    void DoDestroyValues(T* first, T* last);
    unsigned long size() const;
    T& operator[](unsigned long i);
};

template <typename T, typename Allocator>
vector<T, Allocator>::vector() {}

template <typename T, typename Allocator>
vector<T, Allocator>::~vector() {
    DoDestroyValues(this->mpBegin, this->mpEnd);
}

template <typename T, typename Allocator>
void vector<T, Allocator>::DoDestroyValues(T*, T*) {}

template <typename T, typename Allocator>
unsigned long vector<T, Allocator>::size() const {
    return (unsigned long)(this->mpEnd - this->mpBegin);
}

template <typename T, typename Allocator>
T& vector<T, Allocator>::operator[](unsigned long i) {
    return this->mpBegin[i];
}
}  // namespace eastl

// A countdown timer (0x14 bytes) used by the tools for cooldowns.
struct Countdown {
    char m_data[0x14];
    Countdown(int a, int b);      // 0x800F5318
    ~Countdown();                 // 0x800BED68
    void Start(float seconds);    // 0x800F5344
    void Reset();                 // 0x800F5490
    void Update();                // 0x800F54A4
    bool IsDone();                // 0x800F5CA0
};

// The controller object a tool reads its Wii Remote through.
struct Controller {
    void StopRumble();            // 0x8002ACD0
    void Rumble(float seconds);   // 0x8002AB38
};

// What Tool+0x44 points at (the player's input context); +0x8 is the controller.
struct ToolOwner {
    char m_pad0[8];
    Controller* m_controller;     // 0x8
    Controller* GetController();  // 0x8002D394
};

struct ProjectileSpec {
    char m_data[0x54];
};
struct ProjectileData {
    int m_kind;                    // 0x00: 0 = Projectile, 1 = Bomb (SpawnProjectiles)
    float m_cooldown;              // 0x04: seconds between charge ticks
    u8 m_08;                       // 0x08: when set, Pressed starts a charge
    char m_pad9[0x17];
    u32 m_20;                      // 0x20
    ProjectileSpec m_specs[4];     // 0x24: one per projectile slot
};

struct ProjectileOwner;
// One projectile (ball or bomb) the tool holds; virtual interface only.
struct Projectile {
    Projectile();                                           // 0x800E8548
    virtual ~Projectile();                                  // +0x08
    virtual void pv0C();
    virtual void pv10();
    virtual void pv14();
    virtual int Query(int a, int b, int c);                 // +0x18
    virtual void pv1C();
    virtual void pv20();
    virtual void pv24();
    virtual void pv28();
    virtual void pv2C();
    virtual void pv30();
    virtual void pv34();
    virtual void pv38();                                    // +0x38
    virtual void pv3C();
    virtual void pv40();
    virtual void pv44();
    virtual void pv48();
    virtual void pv4C();
    virtual void pv50();
    virtual void pv54();
    virtual void pv58();
    virtual void pv5C();
    virtual void pv60();
    virtual void pv64();
    virtual void pv68();
    virtual void pv6C();
    virtual void pv70();
    virtual void pv74();
    virtual void pv78();
    virtual void pv7C();
    virtual void pv80();
    virtual void pv84();
    virtual void pv88();
    virtual void pv8C();
    virtual void pv90();
    virtual void pv94();
    virtual void pv98();
    virtual void pv9C();
    virtual void pvA0();
    virtual void pvA4();
    virtual void pvA8();
    virtual void pvAC();
    virtual void Setup(ProjectileSpec* spec, int mode, ProjectileOwner* launcher, int z); // +0xB0
    virtual void pvB4();
    virtual void pvB8();
    virtual void pvBC();
    virtual void pvC0();
    virtual void pvC4();
    virtual bool IsLaunchable();                            // +0xC8
    void Detach();                                          // 0x800E8A7C (empty)
    char m_pad4[0x68];                                      // 0x6C bytes
};
// Bomb derives from the concrete 0x6C-byte Projectile (vtables 0x805854B0 / 0x80585580;
// the binary's own tags are "...::Projectile::HeapMem" and "...::Bomb::HeapMem").
struct Bomb : Projectile {
    char m_pad6C[0x54];                                     // 0xC0 bytes
    Bomb();                                                 // 0x800E93AC
};
struct SoundVoice {
    void Release();                                         // 0x80028614
};

// ---------------------------------------------------------------------------
// Throw parameters (PQRS::Data::ToolData::ThrowParams, 0x40 bytes). Field names
// are the data keys, decoded in docs/throw-mod-design.md.
// ---------------------------------------------------------------------------
struct SwingParams {
    float startTrackAccMagThreshold;     // 0x00 start_track_acc_mag_threshold
    float minTanAccRecord;               // 0x04 min_tan_acc_record
    float minThrowCentThreshold;         // 0x08 min_throw_cent_threshold
    float trackingToFalloffDeadzone;     // 0x0C tracking_to_falloff_mag_deadzone
    float falloffToTrackingDeadzone;     // 0x10 falloff_to_tracking_mag_deadzone
    float maxThrowStrength;              // 0x14 max_throw_strength
    float clampMinPercent;               // 0x18 clamp_min_strength_percent
    float clampMaxPercent;               // 0x1C clamp_max_strength_percent
};

struct FireParams {
    float minPercentToFire;              // 0x00 (0x20) min_strength_percent_to_fire
    float strengthScale;                 // 0x04 (0x24) strength_scale
    float minPercentLight;               // 0x08 (0x28) min_percent_light
    float percentMed;                    // 0x0C (0x2C) percent_med_threshold
    float percentHeavy;                  // 0x10 (0x30) percent_heavy_threshold
    float percentPerfect;                // 0x14 (0x34) percent_perfect_threshold
};

struct RumbleParams {
    float minSeconds;                    // 0x00 (0x38) min_fire_rumble_aftershock_seconds
    float secondsPerPercent;             // 0x04 (0x3C) add_fire_rumble_aftershock_by_strength_percent_seconds
};

struct ThrowParams {
    SwingParams m_swing;                 // 0x00
    FireParams m_fire;                   // 0x20
    RumbleParams m_rumble;               // 0x38
    const SwingParams* GetSwing() const;   // 0x80159234
    const FireParams* GetFire() const;     // 0x801597DC
    const RumbleParams* GetRumble() const; // 0x80159BC0
};

// A sound handle, passed by value.
struct SoundId {
    u32 m_value;
    SoundId(const u32& handle);          // 0x8000C4A8
};

struct SoundVoice;
struct SoundEmitter {
    u32 m_0;
    void PlayAt(const Vector4* pos, int a, int b, SoundVoice** voice, float range);  // 0x80124BD0
};
// Passed by value to ProjectileOwner::Setup.
struct SoundSpec {
    u32 m_0;
    SoundEmitter m_emitter;
};

// A sound cue in the tool's data (0x2C bytes); +0 is its id.
struct SoundCue {
    SoundId m_id;                        // 0x00
    char m_pad4[0x14];
    SoundSpec m_spec;                    // 0x18
    char m_pad20[0xC];
    void Play(void* player, float volume);  // 0x80124D70
    void Stop(void* player);                // 0x80124E20
};

// The sound block of a ToolData, at ToolData+0x34.
struct ToolSounds {
    char m_pad0[0x58];
    SoundCue m_58;                       // 0x58
    SoundCue m_charge;                   // 0x84: looped while aiming; its id drives UpdateEffect
    SoundCue m_B0;                       // 0xB0
};

struct RefCounted {
    virtual ~RefCounted();         // 0x8001329C
    s32 m_refCount;                // 0x04
    void Release();                // 0x8001326C
};
class ProjectileTool;
struct HudThing;
struct ProjectileOwner : RefCounted {
    ProjectileOwner(struct OwnerInfo* who);   // 0x800E72E8
    void Setup(HudThing* h, u32 a, int mode, SoundSpec spec, ProjectileTool* tool);  // 0x800E759C
    void SetHeld(bool held);       // 0x801566C4
    bool IsBusy();                 // 0x800E8494
    char m_pad8[0x30];
    bool m_held;                   // 0x38
    char m_pad39[0xB];
};

class Tool;
struct InputHub;
struct ToolContext {
    u32 m_0;
    int m_index;                         // 0x4: passed to the tool constructors
};

// PQRS::Data::ToolData (0x144 bytes).
struct ToolData {
    char m_pad0[0x1C];
    char m_className[0x18];              // 0x01C: class to build, e.g. "ThrowProjectileTool"

    ToolSounds m_sounds;                 // 0x034
    char m_pad110[0x28];
    ProjectileData* m_projectileData;    // 0x138
    ThrowParams* m_throwParams;          // 0x13C
    ToolSounds* GetSounds();             // 0x8014E198
    ProjectileData* GetProjectileData(); // 0x8014E1A0
    ThrowParams* GetThrowParams();       // 0x80159240
    Tool* CreateTool(InputHub* hub, ToolContext* context, ToolOwner* owner);   // 0x80126878
};

// ---------------------------------------------------------------------------
// History<T, N>: a ring of the last N values with an exponential average.
// N = 6 in the strength tracker (vtable 0x8058394C), N = 16 in ThrowProcessor
// (vtable 0x80582A20).
// ---------------------------------------------------------------------------
// The virtual destructor is declared before the data, which puts the vptr at 0.
template <typename T, int N>
class History {
public:
    virtual ~History();
    T m_initial;       // 0x04: returned while empty
    T m_values[N];     // 0x08
    int m_head;        // 0x08 + 4N: oldest
    int m_tail;        // 0x0C + 4N: next write
    float m_alpha;     // 0x10 + 4N: smoothing factor
    float m_beta;      // 0x14 + 4N: unused here

    History(const T& initial, const T& unused, float alpha, float beta);
    void Clear();
    void Push(const T& v);
    T Average();
    int Next(int i);
    int Count();
    float GetFill();
    bool IsReady();
    bool GetMinMax(T* lo, T* hi);
    bool RangeWithin(const T* lo, const T* hi, float limit);
    bool IsSteady(float limit);
};

template <typename T, int N>
int History<T, N>::Count() {
    int head = m_head; int tail = m_tail; int n = N + 1 - (head - tail); if (!(head > tail)) n = tail - head; return n;
}

template <typename T, int N>
float History<T, N>::GetFill() {
    return (float)Count() / N;
}

// Ready once m_beta (a required fill fraction) is reached; always ready when it is 0.
template <typename T, int N>
bool History<T, N>::IsReady() {
    bool ready = false;
    if (0.0f == m_beta || GetFill() >= m_beta)
        ready = true;
    return ready;
}

template <typename T, int N>
bool History<T, N>::GetMinMax(T* lo, T* hi) {
    if (IsReady()) {
        *lo = 1e37f;
        *hi = 0.0f;
        int n = Count();
        for (int i = 0; i < n; i++) {
            *lo = *lo < m_values[i] ? *lo : m_values[i];
            *hi = *hi > m_values[i] ? *hi : m_values[i];
        }
        return true;
    }
    return false;
}

template <typename T, int N>
bool History<T, N>::RangeWithin(const T* lo, const T* hi, float limit) {
    T d = *hi - *lo;
    if (d < 0.0f)
        d = -d;
    if (d <= limit)
        return true;
    return false;
}

// True when the buffered values span no more than limit.
template <typename T, int N>
bool History<T, N>::IsSteady(float limit) {
    if (IsReady()) {
        T lo, hi;
        if (GetMinMax(&lo, &hi))
            return RangeWithin(&lo, &hi, limit);
    }
    return false;
}

template <typename T, int N>
History<T, N>::History(const T& initial, const T&, float alpha, float beta) {
    m_initial = initial;
    m_head = 0;
    m_tail = 0;
    m_alpha = alpha;
    m_beta = beta;
}

template <typename T, int N>
History<T, N>::~History() {}

template <typename T, int N>
void History<T, N>::Clear() {
    m_head = m_tail = 0;
}

template <typename T, int N>
void History<T, N>::Push(const T& v) {
    m_values[m_tail] = v;
    m_tail = Next(m_tail);
    if (m_tail == m_head)
        m_head = Next(m_head);
}

template <typename T, int N>
T History<T, N>::Average() {
    if (m_head == m_tail)
        return m_initial;
    T avg = m_values[m_head];
    for (int i = Next(m_head); i != m_tail; i = Next(i))
        avg = avg * (1.0f - m_alpha) + m_alpha * m_values[i];
    return avg;
}

template <typename T, int N>
int History<T, N>::Next(int i) {
    i++;
    return i == N ? 0 : i;
}

// ---------------------------------------------------------------------------
// Swing detection
// ---------------------------------------------------------------------------

// One accelerometer sample, 0x30 bytes.
struct ThrowSample {
    Vector4 m_accel;   // 0x00
    int m_10;          // 0x10
    Vector4 m_20;      // 0x20

    ThrowSample();                         // 0x80158DC0
    ThrowSample(const ThrowSample& s);     // 0x80158D60
};

typedef eastl::vector<ThrowSample, PQRS::Allocator> ThrowSampleList;

// Swing state machine state, 0x50 bytes (docs/throw-mod-design.md). The gaps are
// alignment padding (Vector4 is 16-aligned).
struct SwingState {
    int m_state;       // 0x00: 0..3; 2 = tracking
    Vector4 m_accel;   // 0x10: last acceleration
    float m_accum;     // 0x20: accumulated tangential acceleration
    Vector4 m_30;      // 0x30
    bool m_flag;       // 0x40
    int m_phase;       // 0x44: 1 swinging, 2 fall-off

    SwingState(int state);                        // 0x80157EB0
    void Reset(int state);                        // 0x80157FA8
    void Step(ThrowSample* sample, const SwingParams* params);  // 0x801580F4
    bool IsState(int state);                      // 0x80157F10
    bool IsSwinging();                            // 0x801580E0
    Vector4 GetTangential();                      // 0x80158370
    float GetTangentialMagnitude();               // 0x80158330
    void Decay(const Vector4* tangential, const SwingParams* params, float* accum);   // 0x80158000
    void Accumulate(const Vector4* delta, const Vector4* tangential, const SwingParams* params,
                    float* accum, float centripetal);                              // 0x80158084
    void EnterIfSteady(int state, const SwingParams* params, History<float, 16>* h);   // 0x801583E0
    void EnterIfUnsteady(int state, const SwingParams* params, History<float, 16>* h); // 0x80158658
    void Analyse(const SwingParams* params, History<float, 16>* h);                  // 0x801586A4
    float GetAccelMagnitude();                    // 0x801583D8
    float GetStrength();                          // 0x80157F24
    void ClearFalloff();                          // 0x80157F90
    float GetCentripetal() const;                 // 0x80158328
    int GetPhase();                               // 0x80159768
};

// PQRS::Game::ProjectileTool::ThrowProcessor (0x100 bytes; class from its new tag).
struct ThrowProcessor {
    SwingState m_current;            // 0x00
    SwingState m_previous;           // 0x50: m_current before the last Feed
    History<float, 16> m_history;    // 0xA0
    bool m_F8;                       // 0xF8

    ThrowProcessor();                                                  // 0x80158788
    ~ThrowProcessor();                                                 // 0x80158854
    void Feed(ThrowSampleList& samples, const SwingParams* params);    // 0x801588B0
    void Finish(const SwingParams* params);                            // 0x801589F8
    bool IsValidThrow(const SwingParams* params);                      // 0x80158ACC
    void Reset(bool full);                                             // 0x80158B14
    SwingState* GetPreviousState();                                    // 0x80159774
    ThrowProcessor* GetResult();                                       // 0x80159770
};

// The throw tool's strength tracker at ThrowProjectileTool+0x2B8 (0x40 bytes).
struct ThrowStrengthTracker {
    float m_ratio;                   // 0x0: raw / max_throw_strength
    float m_peak;                    // 0x4: peak ratio this throw
    float m_clamped;                 // 0x8: clamp(max(peak, ratio), lo, hi)
    float m_divisor;                 // 0xC: clamp_max, divides m_clamped for the percent
    History<float, 6> m_history;     // 0x10

    static const float s_zero;       // 0x805E1838
    static const float s_zero2;      // 0x805E183C

    ThrowStrengthTracker(float alpha);                               // 0x80158F7C
    ~ThrowStrengthTracker();                                         // 0x80158EE0
    void Reset();                                                    // 0x801595D0
    void Set(float raw, float max, float lo, float hi);              // 0x8015A674
    void Update(float raw, float max, float lo, float hi, bool peak);// 0x8015A524
    void Record(ThrowProcessor* result);                             // 0x8015A6D4 (empty)
    float GetPercent();                                              // 0x8015A6A8
    float GetSmoothed();                                             // 0x80159FB4
};

// ---------------------------------------------------------------------------
// Tools
// ---------------------------------------------------------------------------

// Input-listener interface shared with the cameras, Player and EditorAgent (vtable
// slots +0x08..+0x28). Declares its virtuals before any data, so the vptr is at 0.
// The input dispatcher a listener registers with.
struct InputHub {
    void Unregister(class InputListener* l, u32 mask);   // 0x8002F514
};

class InputListener {
public:
    virtual ~InputListener();                 // +0x08
    virtual void il0C();                      // +0x0C 0x8002D894
    virtual void il10();                      // +0x10 0x8002D8CC
    virtual void il14();                      // +0x14 0x8002D904
    virtual void il18();                      // +0x18 0x8002D93C
    virtual void il1C();                      // +0x1C 0x8002E5D0
    virtual void il20();                      // +0x20 0x8002E654
    virtual void il24();                      // +0x24 0x8002FF44
    virtual void il28();                      // +0x28 0x80030044

    InputHub* m_hub;                          // 0x04: what the listener is registered with

    InputListener();                          // 0x8000D040 (vtable 0x805706D8)
};

// Tool sub-objects whose code lives elsewhere.
struct ToolCursor {
    u32 m_data[4];
    ToolCursor();                  // 0x8002BC3C
    ~ToolCursor();                 // 0x8002BDCC
    void Refresh();                // 0x8002C084
};
struct InputBindings {
    Vector4 m_data[0x16];
    ~InputBindings();              // 0x800C6F24
};
struct ToolTarget {
    Vector4 m_data[8];
};

class Level;
Level* GetLevel();                           // 0x800BB018 (returns g_level)

// Tool base class (0x280 bytes), vtable 0x80584E68.
class Tool : public InputListener {
public:
    virtual void Init();                                  // +0x2C
    virtual void Shutdown();                              // +0x30
    virtual void Update();                                // +0x34
    virtual void PostUpdate();                            // +0x38
    virtual void Render();                                // +0x3C
    virtual void Cancel();                                // +0x40
    virtual void Reset();                                 // +0x44
    virtual void vf48();                                  // +0x48
    virtual void OnActivatePressed(float dt);             // +0x4C
    virtual void OnActivateHeld(float dt);                // +0x50
    virtual void OnActivateReleased(bool cancel, float f);// +0x54
    virtual void vf58(float dt);                          // +0x58
    virtual void vf5C();                                  // +0x5C
    virtual void vf60();                                  // +0x60
    virtual void vf64();                                  // +0x64
    virtual void vf68();                                  // +0x68
    virtual void vf6C();                                  // +0x6C
    virtual void vf70();                                  // +0x70
    virtual void vf74();                                  // +0x74
    virtual int GetMode();                                // +0x78
    virtual void vf7C();                                  // +0x7C
    virtual struct Pickable* PickTarget(Vector4* pos, Vector4* normal);  // +0x80
    virtual void vf84();                                  // +0x84
    virtual void UpdateBusy();                            // +0x88
    virtual bool CanUse(void* who);                       // +0x8C
    virtual bool IsEngaged();                             // +0x90
    virtual int vf94();                                   // +0x94
    virtual void vf98();                                  // +0x98
    virtual void vf9C();                                  // +0x9C
    virtual void vfA0();                                  // +0xA0
    virtual void RefuseUse(bool keepFlags);               // +0xA4: no charges left
    virtual void vfA8();                                  // +0xA8
    virtual bool IsIdle();                                // +0xAC
    virtual void vfB0();                                  // +0xB0

    char m_pad8[8];
    Vector4 m_10;                  // 0x010
    Vector4 m_20;                  // 0x020
    ToolCursor m_cursor;           // 0x030
    int m_index;                   // 0x040
    ToolOwner* m_owner;            // 0x044
    char m_pad48[8];
    Vector4 m_aim;                 // 0x050
    ToolData* m_toolData;          // 0x060
    InputBindings m_bindings;      // 0x070
    ToolTarget m_targetInfo;       // 0x1D0
    Vector4 m_target;              // 0x250
    Vector4 m_260;                 // 0x260
    u32 m_270;                     // 0x270: from the tool's setup data (+0x28)
    bool m_enabled;                // 0x274: true while the activate button is down
    bool m_busy;                   // 0x275
    int m_charges;                 // 0x278: uses left (setup data +0x10)
    bool m_27C;                    // 0x27C
    bool m_recentlyFired;          // 0x27D

    Tool(InputHub* hub, int index, ToolOwner* owner, ToolData* data);   // 0x8015AAAC
    virtual ~Tool();
    void PressThunk(float dt);     // 0x8015B9B8
    void HeldThunk(float dt);      // 0x8015B880
    void ReleaseThunk(float f);         // 0x8015B86C
    void Thunk58(float dt);        // 0x8015B80C
    void Thunk68();                // 0x8015B858
    void Thunk6C();                // 0x8015B844
    void Thunk70();                // 0x8015B830
    void Thunk74();                // 0x8015B81C
    void Thunk98();                // 0x8015AE80
    void Thunk9C();                // 0x8015AD48
    void ThunkA0();                // 0x8015AD38
    void SetAim(const Vector4& aim);   // 0x8015BA20
    void* GetPointer();            // 0x8015BB8C
    void* GetBlocker();            // 0x8015C130
    ToolOwner* GetOwner();         // 0x8014E9D4
    ToolSounds* GetSounds();       // 0x8014E190
    void* GetPlayer();             // 0x8015C220
    bool IsBlocked();              // 0x8015C07C
};

// ProjectileTool (0x2C0 bytes), vtable 0x80583DE8.
struct SoundVoice;
class ProjectileTool : public Tool {
public:
    virtual void BeginCharge();                           // +0xB4
    virtual void PlayFireSound();                         // +0xB8

    Projectile* m_projectiles[4];  // 0x280
    Countdown m_cooldown;          // 0x290
    bool m_charging;               // 0x2A4: set by BeginCharge (rumble on), cleared on release
    ProjectileOwner* m_launcher;      // 0x2A8: built by Init (0x44 bytes)
    SoundVoice* m_2AC;             // 0x2AC
    SoundVoice* m_2B0;             // 0x2B0
    float m_2B4;                   // 0x2B4: countdown used by Tick (mode 6)

    ProjectileTool(InputHub* hub, int index, ToolOwner* owner, ToolData* data);
    virtual ~ProjectileTool();
    struct Shot* FireFree(float speed, float f2, int a, int slot);      // 0x801568B8
    ProjectileData* GetProjectileData();   // 0x80156AFC
    void SpawnProjectiles(ProjectileSpec* specs, int kind);   // 0x801567B4
    bool HasCharges();             // 0x80157008
    void ThunkB0();                // 0x801573CC
    void ClearTrajectory();        // 0x801573E0
    void Tick(float dt);           // 0x80157764
    void SetLocked(bool locked);   // 0x8015707C
    void DrawTrajectory(float dt); // 0x801578B0
    virtual void Render();
    virtual void vf84();
    virtual void vfB0();
    virtual void OnActivateHeld(float dt);
    virtual void Init();
    virtual void Shutdown();
    virtual void Update();
    virtual void PostUpdate();
    virtual void Reset();
    virtual void OnActivateReleased(bool cancel, float f);
    virtual void UpdateBusy();
    virtual bool IsIdle();
};

// ThrowProjectileTool (0x340 bytes), vtable 0x80583890: balls and bombs.
class ThrowProjectileTool : public ProjectileTool {
public:
    ThrowStrengthTracker m_tracker;  // 0x2B8
    bool m_locked;                   // 0x2F8: a target was locked on press
    int m_grade;                     // 0x2FC: last throw, 0 light .. 3 perfect; -1 at start
    u32 m_flags;                     // 0x300
    ThrowProcessor* m_processor;     // 0x304
    int m_effect;                    // 0x308: effect index for Render
    u32 m_30C;                       // 0x30C
    Countdown m_firedTimer;          // 0x310
    char m_pad324[0xC];
    Vector4 m_fireAim;                  // 0x330

    ThrowProjectileTool(InputHub* hub, int index, ToolOwner* owner, ToolData* data);
    virtual ~ThrowProjectileTool();
    virtual void Update();
    virtual void PostUpdate();
    virtual void Reset();
    virtual void OnActivatePressed(float dt);
    virtual void OnActivateHeld(float dt);
    virtual void OnActivateReleased(bool cancel, float f);
    virtual int GetMode();
    virtual void UpdateBusy();
    virtual bool CanUse(void* who);
    virtual void RefuseUse(bool keepFlags);
    virtual void vfA8();
    virtual bool IsIdle();
    virtual void vfB0();

    void FeedSamples();                    // 0x80159090
    void OnFired(struct Shot* shot);       // 0x80159874
    struct Shot* FireAtTarget(float speed, float f2, int a, int slot);  // 0x80159C08
    void SetLob();                         // 0x8015A6D8 (empty)
    ThrowParams* GetThrowParams();         // 0x80159238
    float GetThrowSpeed();                 // 0x8015977C
    int GetGrade();                        // 0x801597E4
    int GetLastGrade() const;              // 0x800F9A18
    void UpdateEffect();                   // 0x80159EC8
    void SetFlags(u32 mask);               // 0x8015A868
    void ClearFlags(u32 mask);             // 0x8015A8A4
    void ClearPending(u32 id);             // 0x8015A50C
    Vector4 GetLockPosition();             // 0x8015A45C
};

// HoseTool (0x2C0 bytes), vtable 0x805830E8: a ProjectileTool with its own vtable.
class HoseTool : public ProjectileTool {
public:
    HoseTool(InputHub* hub, int index, ToolOwner* owner, ToolData* data);   // 0x80156234
    virtual ~HoseTool();                                             // 0x80156270
};

// ColorWheelTool (0x280 bytes), vtable 0x80583260.
class ColorWheelTool : public Tool {
public:
    ColorWheelTool(InputHub* hub, int index, ToolOwner* owner, ToolData* data);   // 0x80151504
    virtual ~ColorWheelTool();                                             // 0x80151540
};

namespace PQRS {
// A zeroed word (blocks.h names it; constructor 0x800E2814).
struct BlockWord {
    u32 m_0;
    BlockWord();
};
}  // namespace PQRS
struct ConstraintPicker {
    Vector4 m_0;
    ConstraintPicker();                 // 0x80020CBC
};
struct ConstraintPreview {
    u32 m_data[5];
    ConstraintPreview();                // 0x8012DACC
    ~ConstraintPreview();               // 0x8012D79C
};

// ConstraintTool (0x330 bytes), vtable 0x80583958.
class ConstraintTool : public Tool {
public:
    char m_pad280[4];
    float m_284;                   // 0x284
    float m_288;                   // 0x288
    char m_pad28C[4];
    int m_290;                     // 0x290: cleared by the destructor
    int m_294;                     // 0x294
    int m_298;                     // 0x298
    Vector4 m_2A0;                 // 0x2A0
    Vector4 m_2B0;                 // 0x2B0
    float m_2C0[4];                // 0x2C0
    Vector4 m_2D0;                 // 0x2D0
    Vector4 m_2E0;                 // 0x2E0
    PQRS::BlockWord m_2F0;         // 0x2F0
    PQRS::BlockWord m_2F4;         // 0x2F4
    char m_pad2F8[4];
    bool m_2FC;                    // 0x2FC
    bool m_2FD;                    // 0x2FD
    ConstraintPicker m_300;        // 0x300
    int m_310;                     // 0x310
    char m_pad314[4];
    bool m_318;                    // 0x318
    u8 m_319;                      // 0x319: 0xFF after construction
    ConstraintPreview m_31C;       // 0x31C

    ConstraintTool(InputHub* hub, int index, ToolOwner* owner, ToolData* data);   // 0x80151884
    virtual ~ConstraintTool();                                             // 0x80151938
};

#endif
