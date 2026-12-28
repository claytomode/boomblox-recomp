// match-compiler: GC/3.0a5.2
// SwingState::Step, the swing state machine. With every Wii compiler in the package it
// stops at 97%: the aligned-frame epilogue restores f30/f31 with "li r0,-8; psq_lx",
// which only the GC/3.0 builds emit (see decomp/notes/tools.md, compiler notes).
#include "tools.h"

// 0x801580F4
void SwingState::Step(ThrowSample* sample, const SwingParams* params) {
    Vector4 prev(m_accel);
    m_accel = sample->m_accel;
    float mag = GetAccelMagnitude();
    Vector4 tangential = GetTangential();
    GetTangentialMagnitude();
    float centripetal = GetCentripetal();
    Vector4 dir = 0.0f != mag ? sample->m_accel * (1.0f / mag) : Vector4::Zero();
    Vector4 delta;
    delta.SetDifference(sample->m_accel, prev);
    if (mag < 0.8f) {
        if (m_flag) {
            m_flag = false;
            m_phase = 2;
            m_accum = 0.0f;
        }
    } else if (!m_flag) {
        if (m_phase != 2)
            m_phase = 1;
        m_flag = true;
    }
    if (IsState(0))
        m_state = 1;
    if (IsState(1)) {
        if (mag > params->startTrackAccMagThreshold)
            m_state = 2;
        else
            Decay(&tangential, params, &m_accum);
    }
    if (IsState(2)) {
        if (IsSwinging())
            Accumulate(&delta, &tangential, params, &m_accum, centripetal);
    } else if (IsState(3)) {
        Decay(&tangential, params, &m_accum);
    }
}

