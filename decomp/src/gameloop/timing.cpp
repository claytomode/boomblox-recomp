// Frame timing and physics stepping inside the game block (default game flags).
#include "gameloop.h"

// 0x800B9B50
float GetRefreshHz() { return g_refreshHz; }

// 0x8013D7E0
float GetTickSeconds() { return 1.0f / GetRefreshHz(); }

// 0x8013D808
float GetTickMs() { return GetTickSeconds() * 1000.0f; }

// 0x800FD47C. Havok always gets the full 1 / g_refreshHz; the per-object step is
// clamped to maxStep.
void PhysicsManager::Update(float maxStep, void* arg) {
    if (m_paused) {
        return;
    }
    float dt = 1.0f / GetRefreshHz();
    if (maxStep > dt) {
        maxStep = dt;
    }
    m_lastStep = maxStep;
    GetPhysicsAux()->ResetIfIdle();
    if (g_modeWord.GetValue() == 1) {
        GetPhysicsAux()->Step(m_world, maxStep);
    }
    World_UpdateObjects(GetWorld());
    for (GlList<PhysicsController*>::const_iterator it = m_controllers.begin(); it != m_controllers.end(); ++it) {
        if ((*it)->Step(maxStep, arg)) {
            PhysicsController_OnStepDone(*it, 1);
        }
    }
    for (GlList<PhysicsListener*>::const_iterator it = m_listeners.begin(); it != m_listeners.end(); ++it) {
        PhysicsListener_Step(*it, maxStep, arg);
    }
    hkWorld_stepDeltaTime(m_world, dt);
}
