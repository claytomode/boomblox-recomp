// match-flags: -O4,p -inline auto -fp_contract on
// EA framework scheduler (0x802A4F84-0x802A5900). This TU was built with inlining
// on: every surviving call goes forward in the file (see decomp/notes/gameloop.md).
#include "gameloop.h"

// ---- TU data (.bss 0x8061A3A0-0x8061ACD8, .sbss r13-0x4D2C..-0x4D04) ----
// Defined here so the compiler can address them from one base, as the original does.
CommandLine g_commandLine;            // 0x8061A3A0
SchedFrameTimes s_frameTimes;         // 0x8061A950
SchedTickHistory s_tickHistory;       // 0x8061A960
static u8 s_unknown_8061A974[0x324];  // 0x8061A974: not identified
FixedTime s_schedTimes[3];            // 0x8061AC98
FixedTime s_schedPeriods[3];          // 0x8061ACB0
FixedTime s_renderStamps[2];          // 0x8061ACC8

static bool s_haveStartTime;          // 0x805E43D9
static OSTime s_startTime;            // 0x805E43E0
static char s_haveLastTime;           // 0x805E43F0: tested like a compiler guard
static FixedTime s_lastTime;          // 0x805E43F8

bool s_schedEnabled;                  // 0x805E43D8
TimeManager* s_timeManager;           // 0x805E4400

// Timebase ticks since the first call (inlined into its callers).
static inline OSTime GetTicksSinceStart() {
    OSTime time = OSGetTime();
    if (!s_haveStartTime) {
        s_startTime = time;
        s_haveStartTime = true;
    }
    return time - s_startTime;
}

// The same, as a FixedTime (inlined into Scheduler_Update).
static inline FixedTime GetTimeSinceStart() {
    OSTime time = OSGetTime();
    if (!s_haveStartTime) {
        s_startTime = time;
        s_haveStartTime = true;
    }
    return FixedTime(time - s_startTime, GL_TIMER_CLOCK / 1000);
}

// 0x802A47A8
CommandLine* CommandLine_Get() { return &g_commandLine; }

// 0x802A47B4
CommandLine* CommandLine_Get2() { return &g_commandLine; }

// 0x802A4E24
void Scheduler_Reset() {
    Scheduler_SetEnabled();
    s_schedMode = 0;
    s_frameTimes.m_now = 0;
    s_frameTimes.m_tickTime = 0;
    s_frameTimes.m_renderTime = 0;
    s_frameTimes.m_renderDue = 0;
    s_tickHistory.m_due[0] = 0;
    s_tickHistory.m_tickTime[0] = 0;
    s_tickHistory.m_due[1] = 0;
    s_tickHistory.m_tickTime[1] = 0;
    s_tickHistory.m_index = 0;
}

// 0x802A4E80
void Scheduler_CreateTimeManager() { TimeManager::CreateInstance(); }

// 0x802A4E84
void Scheduler_SetEnabled() { s_schedEnabled = true; }

// 0x802A4E90
int Scheduler_GetElapsedMs() { return GetTicksSinceStart() / (GL_TIMER_CLOCK / 1000); }

// 0x802A4F84
void Scheduler_SetRates(float tickHz, float renderHz) {
    for (u32 i = 0; i < 3; i++) {
        s_schedTimes[i].SetMs(0);
    }
    s_renderStamps[0].SetMs(0);
    s_renderStamps[1].SetMs(0);
    s_renderStampIndex = 0;
    g_schedClient = NULL;
    Scheduler_SetTickPeriod(1.0f / tickHz);
    Scheduler_SetRenderHz(renderHz);
}

// 0x802A5040
bool Scheduler_Update() {
    bool ticked = false;
    bool rendered = false;
    int units;

    Scheduler_Sleep();
    FixedTime now = GetTimeSinceStart();
    if (!s_haveLastTime) {
        s_lastTime = now;
        s_haveLastTime = 1;
    }
    FixedTime delta = now - s_lastTime;
    FixedTime limit;
    limit.SetMs(100);
    if (delta > limit) {
        delta.SetMs(100);
    }
    s_schedTimes[0] += delta;
    s_lastTime = now;
    s_schedTimes[0].GetThirdMs(&units);
    s_frameTimes.m_now = units;

    bool tickDue = s_schedTimes[0] >= s_schedTimes[2];
    if (tickDue) {
        s_schedTimes[2] += s_schedPeriods[2];
        s_renderStampIndex ^= 1;
        s_renderStamps[s_renderStampIndex] = s_schedTimes[2];
        s_schedTimes[2].GetThirdMs(&units);
        int mode = Scheduler_GetMode();
        switch (mode) {
        case 0:
            s_frameTimes.m_tickTime += (int)(1000.0f * Scheduler_GetTickPeriod()) * 3;
            break;
        }
        s_schedMode = mode;
        s_tickHistory.m_index ^= 1;
        s_tickHistory.m_due[s_tickHistory.m_index] = units;
        s_tickHistory.m_tickTime[s_tickHistory.m_index] = s_frameTimes.m_tickTime;
        g_schedClient->Tick();
        ticked = true;
    }
    if (s_schedTimes[2] < s_schedTimes[0]) {
        s_schedTimes[2] = s_schedTimes[0];
    }

    FixedTime due = s_schedTimes[1] + s_schedPeriods[1];
    bool renderDue = s_schedTimes[2] >= due;
    if (renderDue) {
        s_schedTimes[1] += s_schedPeriods[1];
        if (s_schedTimes[1] < s_renderStamps[s_renderStampIndex ^ 1]) {
            s_schedTimes[1] = s_renderStamps[s_renderStampIndex ^ 1];
        }
        s_schedTimes[1].GetThirdMs(&units);
        s_frameTimes.m_renderDue = units;
        float t = 0.0f;
        int cur = s_tickHistory.m_index;
        int span = s_tickHistory.m_due[cur] - s_tickHistory.m_due[cur ^ 1];
        if (span != 0) {
            int off = units - s_tickHistory.m_due[cur ^ 1];
            if (off != 0) {
                t = (float)off / (float)span;
            }
        }
        cur = s_tickHistory.m_index;
        int prev = s_tickHistory.m_tickTime[cur ^ 1];
        s_frameTimes.m_renderTime = prev + (int)((float)(s_tickHistory.m_tickTime[cur] - prev) * t);
        g_schedClient->Render();
        rendered = true;
    }
    if (ticked || rendered) {
        return true;
    }
    return false;
}

// 0x802A54B8
void Scheduler_SetRenderHz(float hz) { Scheduler_SetRenderPeriod(1.0f / hz); }

// 0x802A54C4
void Scheduler_SetClient(SchedulerClient* client) { g_schedClient = client; }

// 0x802A54CC
void Scheduler_SetTickPeriod(float seconds) { s_schedPeriods[2].SetSeconds(seconds); }

// 0x802A54DC
void Scheduler_SetRenderPeriod(float seconds) { s_schedPeriods[1].SetSeconds(seconds); }

// 0x802A54EC
float Scheduler_GetTickPeriod() { return s_schedPeriods[2].GetSeconds(); }

// 0x802A54FC
void TimeManager::CreateInstance() {
    if (!s_timeManager) {
        s_timeManager = new ("TimeManager::Instance") TimeManager;
    }
}

// 0x802A55C8
TimeManager::~TimeManager() {
    Unsubscribe(&s_msgRunningPreTick);
    Unsubscribe(&s_msgPausedPreTick);
    Unsubscribe(&s_msgSetFrozenMode);
}

// 0x802A5650
int Scheduler_GetMode() { return s_timeManager->m_mode; }

// 0x802A565C
FixedTime::FixedTime(int ms) { SetMs(ms); }

// 0x802A568C
FixedTime::FixedTime(u64 ticks, u64 ticksPerMs) { m_value = (ticks << 16) / ticksPerMs; }

// 0x802A56E0
void FixedTime::SetMs(int ms) { m_value = (s64)ms << 16; }

// 0x802A56FC
void FixedTime::SetSeconds(float seconds) {
    float ms = seconds * 1000.0f;
    int whole = (int)ms;
    m_value = ((s64)whole << 16) | (s64)((ms - whole) * 65536.0f);
}

// 0x802A578C
int FixedTime::GetMsRounded() const {
    int ms = (int)(m_value >> 16);
    if ((m_value >> 15) & 1) {
        ms++;
    }
    return ms;
}

// 0x802A57B4
float FixedTime::GetSeconds() const {
    return ((float)(int)(m_value >> 16) + (float)(int)(m_value & 0xFFFF) / 65536.0f) * 0.001f;
}

// 0x802A5820
FixedTime& FixedTime::operator+=(const FixedTime& o) {
    m_value += o.m_value;
    return *this;
}

// 0x802A5844
FixedTime FixedTime::operator+(const FixedTime& o) const { return FixedTime(m_value + o.m_value); }

// 0x802A5874
FixedTime FixedTime::operator-(const FixedTime& o) const { return FixedTime(m_value - o.m_value); }

// 0x802A58A4
bool FixedTime::operator<(const FixedTime& o) const { return m_value < o.m_value; }


// 0x802A58D0 (85%: the low-word mulli is scheduled before the high-word add)
void FixedTime::GetThirdMs(int* out) const { *out = (int)(m_value * 3 / 65536); }

// 0x802BEA64 (same bulk TU, far later)
void TimeManager::HandleMessage(Message* msg) {
    if (msg->m_list == s_msgRunningPreTick.m_list) {
        m_mode = TIME_RUNNING;
    } else if (msg->m_list == s_msgPausedPreTick.m_list) {
        m_mode = TIME_PAUSED;
    } else if (msg->m_list == s_msgSetFrozenMode.m_list) {
        m_mode = TIME_FROZEN;
    }
}
