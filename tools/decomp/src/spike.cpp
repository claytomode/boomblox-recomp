// Feasibility spike: hand-written C++ for 13 small Boom Blox functions, compiled
// with candidate CodeWarrior versions and diffed against the DOL with objdiff.
// Class and member names are ours; layouts come from the disassembly.

extern "C" void* memset(void*, int, unsigned long);

// ---- free functions with floats (0x800B9B50, 0x8013D7E0, 0x8013D808) ----
extern float g_refreshHz;
float GetRefreshHz() { return g_refreshHz; }
float GetTickSeconds() { return 1.0f / GetRefreshHz(); }
float GetTickMs() { return GetTickSeconds() * 1000.0f; }

// ---- 0x80040958: float to int leaf ----
int FloatToInt(float x) { return (int)x; }

// ---- 0x80014738: Ref::Get ----
struct Ref {
    void* p;
    void* Get() const;
};
void* Ref::Get() const { return p; }

// ---- Tools ----
struct Timer {
    char pad[0x10];
    void Reset();
};
struct Window {
    char pad[0x50];
    Window(int);
    float Speed() const;
};
struct Filter {
    char pad[0x58];
    Filter(float, float, const float*, const float*);
    ~Filter();
};
struct SubObject {
    char pad[0x18];
    SubObject(int, int);
};
struct Params {
    float a, b, minSpeed;
};
float Sqrt(float);
extern const float g_filterA;
extern const float g_filterB;

// The game's root classes keep the vptr at 0. CodeWarrior places the vptr after the
// data of the class that declares the first virtual, so the root holds no data.
struct ToolRoot {
    virtual ~ToolRoot();
};
struct Tool : ToolRoot {
    char pad[0x27C];
    Tool();
    virtual ~Tool();
};

struct ProjectileTool : Tool {
    char m_280[0x10];
    SubObject m_290;
    int m_2A8, m_2AC, m_2B0;
    float m_2B4;
    ProjectileTool();
    virtual ~ProjectileTool();
    void Reset();
};

// 0x80156388
ProjectileTool::ProjectileTool() : m_290(0, 0), m_2A8(0), m_2AC(0), m_2B0(0), m_2B4(0.0f) {
    memset(m_280, 0, sizeof(m_280));
}

struct Sample {
    char pad[0x14];
    float x, y, z;
};
struct InputSource {
    const Sample* GetSample();
};
struct ThrowState {
    int GetPhase();
    float GetStrength();
};
struct ThrowResult;
struct ThrowProcessorView {
    ThrowState* GetState();
    ThrowResult* GetResult();
};
struct ThrowStrengthTracker;
struct StrengthSub {
    void Reset();
    void Add(ThrowStrengthTracker*);
};
struct ThrowStrengthTracker {
    float m_0, m_4, m_8, m_C;
    StrengthSub m_10;
    char pad[0x44 - 0x11];
    void Reset();
    void Set(float, float, float, float);
    void Update(float, float, float, float, bool);
    void Finish(ThrowResult*);
};

struct ThrowProjectileTool : ProjectileTool {
    ThrowStrengthTracker m_tracker;  // 0x2B8
    int m_grade;                     // 0x2FC
    int m_300;
    ThrowProcessorView* m_processor; // 0x304
    int m_effect;                    // 0x308
    char pad3[4];
    Timer m_timer;                   // 0x310
    int GetGrade() const;
    void Reset();
    InputSource* GetInput();
    void FeedSamples();
    void UpdateEffect();
    void OnActivateHeld();
};

// 0x8015969C
void ThrowProjectileTool::OnActivateHeld() {
    const Sample* sample = GetInput()->GetSample();
    FeedSamples();
    ThrowState* state = m_processor->GetState();
    ThrowResult* result = m_processor->GetResult();
    if (state->GetPhase() == 2) {
        m_tracker.Set(0.0f, sample->x, sample->y, sample->z);
    } else {
        m_tracker.Update(state->GetStrength(), sample->x, sample->y, sample->z, true);
    }
    m_tracker.Finish(result);
    UpdateEffect();
}

// 0x800F9A18
int ThrowProjectileTool::GetGrade() const { return m_grade; }

// 0x8015A420
void ThrowProjectileTool::Reset() {
    ProjectileTool::Reset();
    m_timer.Reset();
    m_effect = 4;
}

// 0x801595D0
void ThrowStrengthTracker::Reset() {
    m_0 = 0.0f;
    m_8 = 0.0f;
    m_C = 1.0f;
    m_10.Reset();
    m_4 = 0.0f;
}

struct ThrowProcessor {
    Window m_0;
    Window m_50;
    Filter m_A0;
    bool m_F8;
    ThrowProcessor();
    ~ThrowProcessor();
    bool IsValidThrow(const Params* p);
};

// 0x80158788
ThrowProcessor::ThrowProcessor() : m_0(0), m_50(0), m_A0(1.0f, 0.0f, &g_filterA, &g_filterB) {
    m_F8 = false;
}

// 0x80158854
ThrowProcessor::~ThrowProcessor() {}

// 0x80158ACC
bool ThrowProcessor::IsValidThrow(const Params* p) {
    return Sqrt(m_50.Speed()) >= p->minSpeed;
}

// ---- Blocks ----
struct Entity {
    virtual ~Entity();
};
// Sizes are the ones CreateBlock passes to new (0x110, 0x120, 0x130). GoalBlock and
// FloatBlock both write +0x118 (a byte and a word) and are no bigger than MobileBlock,
// so +0x118 is modelled here as a MobileBlock union; the real layout is open.
struct Block : Entity {
    char pad[0x104];
    unsigned char m_108, m_109, m_10A;
    int m_10C;
    Block();
    virtual ~Block();
};
struct MobileBlock : Block {
    float m_110, m_114;
    union {
        int i;
        bool b;
    } m_118;
    int m_11C;
    MobileBlock();
    virtual ~MobileBlock();
};

// 0x801629DC
MobileBlock::MobileBlock() {
    m_108 = 1;
    m_109 = 0;
    m_10A = 0;
    m_10C = 0;
    m_110 = 0.0f;
    m_114 = 1e37f;
}

struct FloatBlock : MobileBlock {
    FloatBlock();
    virtual ~FloatBlock();
};
// 0x80162230
FloatBlock::FloatBlock() { m_118.i = 0; }

struct GoalBlock : MobileBlock {
    GoalBlock();
    virtual ~GoalBlock();
};
// 0x80162830
GoalBlock::GoalBlock() { m_118.b = false; }

struct VanishBlock : MobileBlock {
    char m_120[0x10];
    VanishBlock();
};
struct FireworkBlock : MobileBlock {
    char m_120[0x10];
    FireworkBlock();
};
void* operator new(unsigned long, const char*);

// 0x8015EA70 (cases in the order the bodies are laid out)
Block* CreateBlock(unsigned int subtype) {
    Block* block = 0;
    switch (subtype) {
    case 1:
        block = new ("PQRS::Block::CreateBlock::Block::HeapMem") Block();
        break;
    case 4:
        block = new ("PQRS::Block::CreateBlock::VanishBlock::HeapMem") VanishBlock();
        break;
    case 2:
        block = new ("PQRS::Block::CreateBlock::GoalBlock::HeapMem") GoalBlock();
        break;
    case 0:
    case 3:
    case 6:
    case 7:
    case 8:
        block = new ("PQRS::Block::CreateBlock::MobileBlock::HeapMem") MobileBlock();
        break;
    case 9:
        block = new ("PQRS::Block::CreateBlock::FloatBlock::HeapMem") FloatBlock();
        break;
    case 11:
        block = new ("PQRS::Block::CreateBlock::FireworkBlock::HeapMem") FireworkBlock();
        break;
    }
    return block;
}

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define CLAMP(x, lo, hi) ((x) > (hi) ? (hi) : ((x) < (lo) ? (lo) : (x)))

// 0x8015A524 (caching m_4 in a local found by the audit)
void ThrowStrengthTracker::Update(float strength, float scale, float lo, float hi, bool track) {
    if (strength != 0.0f) {
        m_0 = strength / scale;
        m_C = hi;
        if (track) {
            m_4 = MAX(m_4, m_0);
            m_10.Add(this);
        }
        float peak = m_4;
        m_8 = CLAMP(MAX(peak, m_0), lo, hi);
    }
}

// 0x800D0F04: one Newton step on the hardware reciprocal square root estimate
float RSqrt(float x) {
    float e = __frsqrte(x);
    float t = 1.0f - x * (e * e);
    return t * (0.5f * e) + e;
}
