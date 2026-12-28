// The block subclasses built by CreateBlock: constructors and destructors.
#include "blocks.h"

namespace PQRS {

// 0x80162230
FloatBlock::FloatBlock() {
    m_118 = 0;
}

// 0x80162274
FloatBlock::~FloatBlock() {
    if (m_118) {
        FloatPhysics_Release(m_118);
        m_118 = 0;
    }
}

// 0x80162830
GoalBlock::GoalBlock() {
    m_118 = 0;
}

// 0x80162874
GoalBlock::~GoalBlock() {}

// 0x801629DC
MobileBlock::MobileBlock() {
    m_108 = 1;
    m_109 = 0;
    m_10A = 0;
    m_10C = 0;
    m_110 = 0.0f;
    m_114 = 1e37f;
}

// 0x80161A1C
MobileBlock::~MobileBlock() {}

// 0x80164AE0
VanishBlock::VanishBlock() : m_118(1.0f), m_124(0.0f), m_12C(0) {}

// 0x80164B3C
VanishBlock::~VanishBlock() {
    m_128 = 0;
}

// 0x801619C8
FireworkBlock::FireworkBlock() : m_118(0), m_11C(0.0f), m_120(0.0f), m_124(0) {}

// 0x80161A74
FireworkBlock::~FireworkBlock() {
    if (m_124) {
        m_124->Shutdown(0);
        delete m_124;
        m_124 = 0;
    }
}

}  // namespace PQRS
