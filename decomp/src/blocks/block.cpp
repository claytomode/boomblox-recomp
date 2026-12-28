// PQRS::Block: creation, construction and destruction (0x8015EA70-0x8015F088).
#include "blocks.h"

namespace PQRS {

// (CreateBlock must not be the first function of the file: the scheduler orders its
// prologue differently then.)
// 0x8015F088
void Block::ShutdownPhysics() {
    UnlinkOwner();
    m_data = (BlockData*)0;
    ClearConstraints();
}

// 0x8015FCF0
void Block::DestroyRender() {
    if (m_5C) {
        delete m_5C;
        m_5C = 0;
    }
}


// 0x8015EA70: builds the block class for an archetype subtype; 5, 10 and others: null.
Block* Block::CreateBlock(u32 subtype) {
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

// 0x8015EB78: creates, initialises and adds a block for a placed BlockData record.
Block* Block::Spawn(const Ref<BlockData>& data, void* arg, bool spawnDefaults) {
    Block* block = CreateBlock(data.Get()->m_subtype);
    block->Init(data, arg);
    if (data.Get()->m_flags != 8) {
        GetWorld()->AddEnt(block);
    }
    if (spawnDefaults) {
        block->m_88 = 0.1f;
        block->m_8C = 1.1f;
        block->m_90 = 15.0f;
    }
    return block;
}

// 0x8015EC48
Block::Block()
    : m_body(0), m_data(0, true), m_38(-1), m_3C(-1), m_50(0), m_54(0), m_5C(0), m_60(0),
      m_64(0), m_68(0), m_6C(0), m_70(0), m_74(11), m_78(0), m_7C(11), m_ownData(0, true), m_84(-1),
      m_88(1.0f), m_8C(0.0f), m_90(0.0f), m_A0(0.8f, -0.5f, 0.1f), m_104(0) {
    m_type = 2;
}

// 0x8015EF20
Block::~Block() {
    delete m_6C;
    m_6C = 0;
    GetWorld()->RemoveEnt(this);
    ShutdownPhysics();
    if (m_body) {
        hkReferencedObject_RemoveReference(m_body);
        m_body = 0;
    }
    if (m_54) {
        m_54->Shutdown(0);
        delete m_54;
    }
    DestroyRender();
    if (m_60) {
        delete m_60;
        m_60 = 0;
    }
}

}  // namespace PQRS
