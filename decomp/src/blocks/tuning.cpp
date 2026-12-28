// Block tuning accessors and the per-subtype tuning value.
#include "blocks.h"

namespace PQRS {

// 0x80164124
BlockTuningPart* BlockTuning::GetPart08() {
    return (BlockTuningPart*)(m_0 + 0x08);
}

// 0x8016240C
BlockTuningPart* BlockTuning::GetPart10() {
    return (BlockTuningPart*)(m_0 + 0x10);
}

// 0x80162228
BlockTuningPart* BlockTuning::GetPart28() {
    return (BlockTuningPart*)(m_0 + 0x28);
}

// 0x80164250
BlockTuningPart* BlockTuning::GetPart48() {
    return (BlockTuningPart*)(m_0 + 0x48);
}

// 0x80164384
BlockTuningPart* BlockTuning::GetPart68() {
    return (BlockTuningPart*)(m_0 + 0x68);
}

// 0x800BE544 (+0x48)
u32 Block::GetSubtype() {
    return m_data.Get()->m_subtype;
}

// 0x80164A64 (+0xE0)
f32 MobileBlock::GetTypeParam() {
    switch (GetSubtype()) {
    case 6:
        return GetBlockTuning()->GetPart48()->m_0;
    case 7:
        return GetBlockTuning()->GetPart08()->m_0;
    case 11:
        return GetBlockTuning()->GetPart28()->m_0;
    }
    return 0.0f;
}

}  // namespace PQRS
