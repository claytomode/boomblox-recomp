// match-flags: -O4,p -inline auto -fp_contract on
// RenderWare-style event handlers (EA framework, 0x802E6268-0x802E63E4).
#include "gameloop.h"

// Unsubscribe comes first here only so its loop lands at the same alignment as in
// the original (CodeWarrior pads loop heads by address).
static inline MsgNode* FindNode(MsgList* list, EventHandler* handler) {
    for (MsgNode* node = list->m_next; node != list; node = node->m_next) {
        if (node->m_handler == handler) {
            return node;
        }
    }
    return list;
}

// 0x802E6320
void EventHandler::Unsubscribe(MsgId* id) {
    MsgList* list = id->m_list;
    if (list == g_nullMsgList) {
        return;
    }
    if (id->m_count == 0) {
        return;
    }
    MsgNode* node = FindNode(list, this);
    if (node == list) {
        return;
    }
    id->m_count--;
    if (--node->m_refs != 0) {
        return;
    }
    if (((u8*)list)[0x13]) {
        // The list is being dispatched: leave the node for later.
        node->m_handler = NULL;
        ((u8*)list)[0x12] = 1;
        return;
    }
    node->m_prev->m_next = node->m_next;
    node->m_next->m_prev = node->m_prev;
    MsgNodePool* pool = g_msgNodePool;
    pool->m_used--;
    node->m_next = pool->m_free;
    pool->m_free = node;
}

// 0x802E6268
EventHandler::~EventHandler() {
    Message msg;
    msg.m_list = s_msgOnDeleteEntity.m_list;
    msg.m_data = (u32)this;
    if (msg.m_list != g_nullMsgList) {
        Msg_Send(&msg);
    }
    s_eventHandlerCount--;
    Unsubscribe(&s_msgDeleteEventHandler);
    Unsubscribe(&s_msgDeleteEntity);
}

// 0x802E6308
void EventHandler::Subscribe(MsgId* id, int arg, u16 priority) {
    if (id->m_list != g_nullMsgList) {
        SubscribeImpl(id, arg, priority);
    }
}

