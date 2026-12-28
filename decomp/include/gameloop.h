// Game loop, frame timing and physics stepping (RBKE69 rev 0).
// Layouts come from the disassembly; names are ours. See decomp/notes/gameloop.md.
#ifndef BB_GAMELOOP_H
#define BB_GAMELOOP_H

#include "common.h"

// common.h has no 64-bit types yet.
typedef signed long long gl_s64;
typedef unsigned long long gl_u64;
#define s64 gl_s64
#define u64 gl_u64

typedef s64 OSTime;
extern "C" OSTime OSGetTime();   // 0x803C6238
// OS_BUS_CLOCK lives at 0x800000F8; the timebase runs at a quarter of it.
#define GL_BUS_CLOCK (*(volatile u32*)0x800000F8)
#define GL_TIMER_CLOCK (GL_BUS_CLOCK / 4)

// ---------------------------------------------------------------------------
// EA framework scheduler (0x802A4F84-0x802A5900).
// ---------------------------------------------------------------------------

// Time value: milliseconds in 48.16 fixed point in a 64-bit integer (high word
// first). Returned in r3:r4 by value.
struct FixedTime {
    s64 m_value;   // 0x0: ms << 16 | fraction

    FixedTime() {}
    FixedTime(s64 value) : m_value(value) {}
    FixedTime(int ms);                       // 0x802A565C
    FixedTime(u64 ticks, u64 ticksPerMs);    // 0x802A568C: ticks * 65536 / ticksPerMs
    void SetMs(int ms);                      // 0x802A56E0
    void SetSeconds(float seconds);          // 0x802A56FC
    int GetMsRounded() const;                // 0x802A578C
    float GetSeconds() const;                // 0x802A57B4
    FixedTime& operator+=(const FixedTime& o);       // 0x802A5820
    FixedTime operator+(const FixedTime& o) const;   // 0x802A5844
    FixedTime operator-(const FixedTime& o) const;   // 0x802A5874
    bool operator<(const FixedTime& o) const;        // 0x802A58A4
    void GetThirdMs(int* out) const;                 // 0x802A58D0: ms * 3, truncated

    // Inlined into Scheduler_Update.
    bool operator>(const FixedTime& o) const { return m_value > o.m_value; }
    bool operator>=(const FixedTime& o) const { return !(m_value < o.m_value); }
};

// Something the scheduler drives (the game's is at 0x805E47C4, vtable 0x805AAEC0).
// CodeWarrior vtables start with two header words, so Tick is at vtbl+0x8.
struct SchedulerClient {
    virtual void Tick();                // vtbl+0x8
    virtual void Render();              // vtbl+0xC
    virtual void SkipFrames(bool skip); // vtbl+0x10
};

// Frame timing published for the rest of the game, in units of 1/3 ms.
struct SchedFrameTimes {
    int m_now;         // 0x0: s_schedTimes[0] at the start of the pass
    int m_tickTime;    // 0x4: advanced by one tick period per tick in mode 0
    int m_renderTime;  // 0x8: interpolated between the last two ticks at render
    int m_renderDue;   // 0xC: next render deadline
};

// The last two ticks, double-buffered by m_index.
struct SchedTickHistory {
    int m_tickTime[2];   // 0x0: SchedFrameTimes::m_tickTime at the tick
    int m_due[2];        // 0x8: the tick deadline at the tick
    int m_index;         // 0x10
};

// The command line (0x5B0 bytes): main passes argc/argv to 0x802A47C0, and flags such
// as "memorylwm" are looked up with 0x802A4874. First .bss object of the scheduler TU.
struct CommandLine {
    u8 m_data[0x5B0];
};
CommandLine* CommandLine_Get();    // 0x802A47A8
CommandLine* CommandLine_Get2();   // 0x802A47B4: same object

// Scheduler state. These are separate globals in one TU's .bss; Scheduler_Update
// addresses them all from the first one (0x8061A3A0, "g_scheduler" in symbols/).
extern CommandLine g_commandLine;     // 0x8061A3A0
extern SchedFrameTimes s_frameTimes;  // 0x8061A950
extern SchedTickHistory s_tickHistory;// 0x8061A960
extern FixedTime s_schedTimes[3];     // 0x8061AC98: now, next render, next tick
extern FixedTime s_schedPeriods[3];   // 0x8061ACB0: ?, render period, tick period
extern FixedTime s_renderStamps[2];   // 0x8061ACC8: tick deadlines, double-buffered
extern int s_renderStampIndex;        // 0x805E43E8 (r13-0x4D18)
extern SchedulerClient* g_schedClient;// 0x805E43EC (r13-0x4D14)
extern int s_schedMode;               // 0x805E43D4 (r13-0x4D2C)

void Scheduler_SetRates(float tickHz, float renderHz);   // 0x802A4F84
bool Scheduler_Update();                                  // 0x802A5040
void Scheduler_SetRenderHz(float hz);                     // 0x802A54B8
void Scheduler_SetClient(SchedulerClient* client);        // 0x802A54C4
void Scheduler_SetTickPeriod(float seconds);              // 0x802A54CC
void Scheduler_SetRenderPeriod(float seconds);            // 0x802A54DC
float Scheduler_GetTickPeriod();                          // 0x802A54EC
int Scheduler_GetMode();                                  // 0x802A5650: TimeManager mode
void Scheduler_Reset();                                   // 0x802A4E24
void Scheduler_CreateTimeManager();                       // 0x802A4E80
void Scheduler_SetEnabled();                              // 0x802A4E84
int Scheduler_GetElapsedMs();                             // 0x802A4E90
extern bool s_schedEnabled;           // 0x805E43D8 (r13-0x4D28)
void Scheduler_Sleep();                                   // 0x80313534 (outside this TU)


// ---------------------------------------------------------------------------
// RenderWare-style message system used by the frame driver (0x802E5000-0x802E7600).
// A registered message id holds a pointer to its subscriber list; a Message is an id
// plus a 32-bit payload. Lists equal to g_nullMsgList have no subscribers.
// ---------------------------------------------------------------------------
struct EventHandler;

struct MsgNode {
    MsgNode* m_next;          // 0x0
    MsgNode* m_prev;          // 0x4 [I]
    EventHandler* m_handler;  // 0x8: NULL once unsubscribed during dispatch
    s16 m_refs;               // 0xC
};

// The list head is a node too; +0x12/+0x13 are dispatch flags [I].
typedef MsgNode MsgList;

// A registered message (8 bytes in .sbss).
struct MsgId {
    MsgList* m_list;   // 0x0
    s16 m_count;       // 0x4: subscriber count [I]
};

// A message to send: list + payload.
struct Message {
    MsgList* m_list;   // 0x0
    u32 m_data;        // 0x4
};

extern MsgList* g_nullMsgList;   // 0x805E46A8 (r13-0x4A58)
void Msg_Register(MsgId* id, const char* name, const char* dataType);   // 0x802E53A0
void Msg_Send(Message* msg);                                            // 0x802E6524

extern int s_eventHandlerCount;   // 0x805E46C8 (r13-0x4A38)

// Base of everything that receives messages; vtable 0x805AAD38.
struct EventHandler {
    EventHandler() { s_eventHandlerCount++; }
    virtual ~EventHandler();                   // vtbl+0x8 (0x802E6268)
    virtual void HandleMessage(Message* msg) = 0;  // vtbl+0xC

    void Subscribe(MsgId* id, int arg, u16 priority);   // 0x802E6308
    void SubscribeImpl(MsgId* id, int arg, u16 priority);  // 0x802E63E4
    void Unsubscribe(MsgId* id);                        // 0x802E6320
};

// Free list for message nodes (r13-0x48F8).
struct MsgNodePool {
    u8 m_0[8];
    MsgNode* m_free;   // 0x8
    int m_used;        // 0xC
};
extern MsgNodePool* g_msgNodePool;   // 0x805E4808

extern MsgId s_msgDeleteEventHandler;  // 0x805E46B0
extern MsgId s_msgDeleteEntity;        // 0x805E46B8
extern MsgId s_msgOnDeleteEntity;      // 0x805E46C0: payload = the handler being destroyed
extern MsgId s_msgSetFrozenMode;       // 0x805E4718
extern MsgId s_msgRunningPreTick;      // 0x805E4720
extern MsgId s_msgPausedPreTick;       // 0x805E4738

// EA TimeManager (name from the allocation tag "TimeManager::Instance"). It tracks
// the system mode from the pre-tick messages it receives; Scheduler_Update only
// advances s_frameTimes.m_tickTime (game time) in mode 0.
enum TimeMode { TIME_RUNNING = 0, TIME_PAUSED = 1, TIME_FROZEN = 2 };
struct TimeManager : EventHandler {
    int m_mode;   // 0x4: TimeMode

    TimeManager() : m_mode(TIME_RUNNING) {
        Subscribe(&s_msgRunningPreTick, 0, 0xFFFF);
        Subscribe(&s_msgPausedPreTick, 0, 0xFFFF);
        Subscribe(&s_msgSetFrozenMode, 0, 0xFFFF);
    }
    virtual ~TimeManager();                      // 0x802A55C8
    virtual void HandleMessage(Message* msg);    // 0x802BEA64
    static void CreateInstance();                // 0x802A54FC
};
extern TimeManager* s_timeManager;   // 0x805E4400 (r13-0x4D00)

// ---------------------------------------------------------------------------
// Frame driver (0x802E90C0-0x802F2D38): the SchedulerClient and its tick/draw.
// ---------------------------------------------------------------------------
struct GameClient : SchedulerClient {
    virtual void Tick();                // 0x802F2CE4
    virtual void Render();              // 0x802F2D04
    virtual void SkipFrames(bool skip); // 0x802F2CE8
};

extern GameClient g_gameClient;   // 0x805E47C4: vtable 0x805AAEC0
extern int g_tickCount;           // 0x805E4780 (r13-0x4980): ticks since boot
extern int s_gameRunning;         // 0x805E2E80 (r13-0x6280): Game_Tick does nothing while 0
extern int s_framesToSkip;        // 0x805E47C0 (r13-0x4940)
extern bool s_drawEnabled;        // 0x805E2E88 (r13-0x6278)
extern int s_drawFrameCount;      // 0x805E47FC (r13-0x4904)

void Game_Tick();       // 0x802E90C0
void Game_DrawFrame();  // 0x802E9830

// ---------------------------------------------------------------------------
// Game block (built like the rest of the game: -inline off).
// ---------------------------------------------------------------------------
extern float g_refreshHz;   // 0x805E4D64: 59.94 or 50, set by video init 0x8036CC84

float GetRefreshHz();       // 0x800B9B50
float GetTickSeconds();     // 0x8013D7E0: 1 / g_refreshHz
float GetTickMs();          // 0x8013D808

// Minimal EASTL-style list, enough for PhysicsManager::Update. Inlining is off in the
// game, so every iterator operation is a real (weak) function.
template <class T> struct GlListNode {
    GlListNode* m_next;   // 0x0
    GlListNode* m_prev;   // 0x4
    T m_value;            // 0x8
};

template <class T> struct GlListAnchor {
    GlListNode<T>* m_next;   // 0x0
    GlListNode<T>* m_prev;   // 0x4
};

// EASTL-style: one template for iterator and const_iterator, a converting
// constructor from iterator, and a free operator!= over both.
template <class T, class Ptr, class Ref> struct GlListIterator {
    GlListNode<T>* m_node;   // 0x0
    GlListIterator(GlListNode<T>* node) : m_node(node) {}
    GlListIterator(const GlListIterator<T, T*, T&>& o) : m_node(o.m_node) {}
    Ref operator*() const { return m_node->m_value; }
    GlListIterator& operator++() {
        m_node = m_node->m_next;
        return *this;
    }
};

template <class T, class PtrA, class RefA, class PtrB, class RefB>
bool operator!=(const GlListIterator<T, PtrA, RefA>& a, const GlListIterator<T, PtrB, RefB>& b) {
    return a.m_node != b.m_node;
}

template <class T> struct GlList {
    typedef GlListIterator<T, T*, T&> iterator;
    typedef GlListIterator<T, const T*, const T&> const_iterator;
    GlListAnchor<T> m_anchor;   // 0x0
    iterator begin() { return iterator(m_anchor.m_next); }
    iterator end() { return iterator((GlListNode<T>*)&m_anchor); }
};

struct hkWorld;
void hkWorld_stepDeltaTime(hkWorld* world, float dt);   // 0x80503270

// Something stepped by the physics manager before Havok (list at +0xC).
struct PhysicsController {
    virtual void vf08();
    virtual bool Step(float dt, void* arg);   // vtbl+0xC: true -> 0x80068914(this, 1)
};
void PhysicsController_OnStepDone(PhysicsController* c, int arg);   // 0x80068914

struct PhysicsListener;
void PhysicsListener_Step(PhysicsListener* l, float dt, void* arg);  // 0x800E7AE4

// Singletons used around the physics step (roles not identified).
struct PhysicsAux {
    void ResetIfIdle();                               // 0x80166AD0
    void Step(hkWorld* world, float dt);              // 0x801679DC
};
PhysicsAux* GetPhysicsAux();                          // 0x80027F0C: returns 0x805FADEC
struct ModeWord {
    int m_0;                                          // 0x0
    int m_value;                                      // 0x4
    u8 m_8[4];                                        // 0x8: size unknown, > 8 (.bss)
    int GetValue() const;                             // 0x800E4A70: returns m_value
};
extern ModeWord g_modeWord;                           // 0x805E920C
struct World;
World* GetWorld();                                    // 0x800E81C4 (name from blocks.txt)
void World_UpdateObjects(World* world);               // 0x800BB86C

// The physics manager; PhysicsManager::Update is "Physics_Step" in symbols/.
struct PhysicsManager {
    void* m_0;                         // 0x0
    hkWorld* m_world;                  // 0x4
    u8 m_8[0x4];                       // 0x8
    GlList<PhysicsController*> m_controllers;   // 0xC
    u8 m_14[0x30 - 0x14];              // 0x14
    GlList<PhysicsListener*> m_listeners;       // 0x30
    u8 m_38[0x4];                      // 0x38
    bool m_paused;                     // 0x3C: Update does nothing while set
    float m_lastStep;                  // 0x40: min(maxStep, 1 / g_refreshHz)

    void Update(float maxStep, void* arg);   // 0x800FD47C
};

// ---------------------------------------------------------------------------
// ShaderCore renderer frame pacing (0x80355678-0x8037183C).
// ---------------------------------------------------------------------------
extern bool s_swapEnable;                 // 0x805E4B90: use s_swapInterval, else 1
extern int s_swapInterval;                // 0x805E4B8C: retraces per shown frame
extern volatile u32 s_retraceCount;       // 0x805E4CB8: post-retrace callback count
extern volatile u32 s_fifoWriteIndex;     // 0x805E4B7C
extern u32 s_fifoCount;                   // 0x805E4BA0: 2 at runtime
extern volatile int s_fifoBusy[];         // 0x8064E908: per FIFO, nonzero while queued
extern volatile bool s_gxRunning;                  // 0x805E3221
extern "C" void GXAbortFrame();           // 0x803D4438

void Gfx_SetSwapInterval(bool enable, int interval);   // 0x803577F0
void Gfx_WaitFifo();                                    // 0x8036CA30: busy-wait

#endif
