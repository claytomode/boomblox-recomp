// ThrowProcessor: swing detection from accelerometer samples, 0x80157EB0-0x80158E2C.
#include "tools.h"

float Abs(float x);   // 0x8001674C

extern const float g_processorInitial;   // 0x805E1A9C
extern const float g_processorUnused;    // 0x805E1AA0

// 0x80157EB0
SwingState::SwingState(int state) {
    m_flag = false;
    m_phase = 0;
    Reset(state);
}

// 0x80157F90
void SwingState::ClearFalloff() {
    if (m_phase == 2)
        m_phase = 0;
}

// 0x80157FA8
void SwingState::Reset(int state) {
    m_state = state;
    m_accel = Vector4::Zero();
    m_accum = 0.0f;
}

// 0x80158328
float SwingState::GetCentripetal() const { return m_accel.GetZ(); }

// 0x801583D8
float SwingState::GetAccelMagnitude() { return Length(&m_accel); }

// 0x80158788
ThrowProcessor::ThrowProcessor()
    : m_current(0), m_previous(0), m_history(g_processorInitial, g_processorUnused, 1.0f, 0.0f) {
    m_F8 = false;
}

// 0x80158854
ThrowProcessor::~ThrowProcessor() {}

// 0x801588B0
void ThrowProcessor::Feed(ThrowSampleList& samples, const SwingParams* params) {
    m_previous = m_current;
    m_current.ClearFalloff();
    for (u32 i = 0; i < samples.size(); i++)
        m_current.Step(&samples[i], params);
    Finish(params);
}

// 0x801589F8
void ThrowProcessor::Finish(const SwingParams* params) {
    float mag = m_current.GetAccelMagnitude();
    m_history.Push(mag);
    m_current.Analyse(params, &m_history);
}

// 0x80158ACC
bool ThrowProcessor::IsValidThrow(const SwingParams* params) {
    return Abs(m_previous.GetCentripetal()) >= params->minThrowCentThreshold;
}

// 0x80158B14
void ThrowProcessor::Reset(bool full) {
    m_previous = SwingState(0);
    m_current = SwingState(full);
    m_history.Clear();
}

// 0x80158D60
ThrowSample::ThrowSample(const ThrowSample& s) : m_accel(s.m_accel), m_10(s.m_10), m_20(s.m_20) {}

// 0x80158DC0
ThrowSample::ThrowSample() : m_accel(Vector4::Zero()), m_10(0), m_20(Vector4::Zero()) {}

// Instantiated here: History<float, 16> (0x801587E8 dtor, 0x80158828 ctor, 0x80158A50 Push,
// 0x80158AB0 Next, 0x80158B90 Clear) and the sample vector's size (0x80158950) and
// operator[] (0x80158978).

// 0x80157F10
bool SwingState::IsState(int state) { return m_state == state; }

// 0x80157F24
float SwingState::GetStrength() {
    if (m_state <= 1 || IsState(3))
        return 0.0f;
    if (IsSwinging())
        return Abs(m_accum);
    return 0.0f;
}

// 0x80158000
void SwingState::Decay(const Vector4* tangential, const SwingParams* params, float* accum) {
    *accum = 0.0f < *accum - (Length(tangential) - params->minTanAccRecord)
                 ? 0.0f
                 : *accum - (Length(tangential) - params->minTanAccRecord);
}

// 0x80158084
void SwingState::Accumulate(const Vector4*, const Vector4* tangential, const SwingParams* params,
                            float* accum, float) {
    float len = Length(tangential);
    if (len >= params->minTanAccRecord)
        *accum += len - params->minTanAccRecord;
}

// 0x801580E0
bool SwingState::IsSwinging() { return m_phase == 1; }

// 0x80158330
float SwingState::GetTangentialMagnitude() {
    Vector4 t = GetTangential();
    return Length(&t);
}

// 0x80158370: the x/y part of the acceleration
Vector4 SwingState::GetTangential() {
    float y = m_accel.GetY();
    return Vector4(m_accel.GetX(), y, 0.0f);
}

// 0x801583E0
void SwingState::EnterIfSteady(int state, const SwingParams* params, History<float, 16>* h) {
    if (h->IsSteady(params->trackingToFalloffDeadzone))
        m_state = state;
}

// 0x80158658
void SwingState::EnterIfUnsteady(int state, const SwingParams* params, History<float, 16>* h) {
    if (!h->IsSteady(params->falloffToTrackingDeadzone))
        m_state = state;
}

// 0x801586A4
void SwingState::Analyse(const SwingParams* params, History<float, 16>* h) {
    if (IsState(3))
        EnterIfUnsteady(2, params, h);
    else if (IsState(2))
        EnterIfSteady(3, params, h);
    if (IsState(5))
        EnterIfUnsteady(4, params, h);
    else if (IsState(4))
        EnterIfSteady(5, params, h);
}
