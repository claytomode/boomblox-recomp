// match-flags: -O4,p -inline auto,level=1 -fp_contract on
// Frame driver (EA framework, 0x802E90C0-0x802F2D38): the game's SchedulerClient,
// the per-tick message broadcast and the system messages.
#include "gameloop.h"

// Current tick messages: the Running or GSCRunning (or Paused) set.
extern Message s_curPreTick;    // 0x805E4788 (r13-0x4978)
extern Message s_curTick;       // 0x805E4790: payload = g_tickCount
extern Message s_curPostTick;   // 0x805E4798

// System messages (names from the strings at 0x80565820).
extern MsgId s_msgSetRunningMode;      // 0x805E4708
extern MsgId s_msgSetPausedMode;       // 0x805E4710
extern MsgId s_msgRunningTick;         // 0x805E4728
extern MsgId s_msgRunningPostTick;     // 0x805E4730
extern MsgId s_msgPausedTick;          // 0x805E4740
extern MsgId s_msgPausedPostTick;      // 0x805E4748
extern MsgId s_msgGSCRunningPreTick;   // 0x805E4750
extern MsgId s_msgGSCRunningTick;      // 0x805E4758
extern MsgId s_msgGSCRunningPostTick;  // 0x805E4760
extern MsgId s_msgGSCPausedPreTick;    // 0x805E4768
extern MsgId s_msgGSCPausedTick;       // 0x805E4770
extern MsgId s_msgGSCPausedPostTick;   // 0x805E4778
extern MsgId s_msgDoRender;            // 0x805E47C8
extern MsgId s_msgDoRenderDirectorsCamera;  // 0x805E47D0
extern MsgId s_msgPreShowRaster;       // 0x805E47E8

extern const char s_typeRwUInt32[];    // 0x805AA728 "RwUInt32"
extern const char s_typeRwCamera[];    // 0x805AA75C "RwCamera*"

// Message names: 4-aligned const arrays in .rodata (0x80565820...), so not string
// literals (readonly literals would be packed unaligned).
static const char k_iMsgSetRunningMode[] = "iMsgSetRunningMode";
static const char k_iMsgSetPausedMode[] = "iMsgSetPausedMode";
static const char k_iMsgSetFrozenMode[] = "iMsgSetFrozenMode";
static const char k_iMsgRunningPreTick[] = "iMsgRunningPreTick";
static const char k_iMsgRunningTick[] = "iMsgRunningTick";
static const char k_iMsgRunningPostTick[] = "iMsgRunningPostTick";
static const char k_iMsgPausedPreTick[] = "iMsgPausedPreTick";
static const char k_iMsgPausedTick[] = "iMsgPausedTick";
static const char k_iMsgPausedPostTick[] = "iMsgPausedPostTick";
static const char k_iMsgGSCRunningPreTick[] = "iMsgGSCRunningPreTick";
static const char k_iMsgGSCRunningTick[] = "iMsgGSCRunningTick";
static const char k_iMsgGSCRunningPostTick[] = "iMsgGSCRunningPostTick";
static const char k_iMsgGSCPausedPreTick[] = "iMsgGSCPausedPreTick";
static const char k_iMsgGSCPausedTick[] = "iMsgGSCPausedTick";
static const char k_iMsgGSCPausedPostTick[] = "iMsgGSCPausedPostTick";
static const char k_iMsgDoRender[] = "iMsgDoRender";
static const char k_iMsgDoRenderDirectorsCamera[] = "iMsgDoRenderDirectorsCamera";
// Used elsewhere in the TU; they sit between the render names.
extern const char k_iMsg_SetEnableDirectorsCamera[] = "iMsg_SetEnableDirectorsCamera";
extern const char k_iMsg_SetDisableDirectorsCamera[] = "iMsg_SetDisableDirectorsCamera";
static const char k_iMsgPreShowRaster[] = "iMsgPreShowRaster";

static inline void SendIfSubscribed(Message* msg) {
    if (msg->m_list != g_nullMsgList) {
        Msg_Send(msg);
    }
}

// 0x802E90C0
void Game_Tick() {
    if (s_gameRunning) {
        SendIfSubscribed(&s_curPreTick);
        s_curTick.m_data = g_tickCount;
        g_tickCount++;
        SendIfSubscribed(&s_curTick);
        SendIfSubscribed(&s_curPostTick);
        // Deferred deletes: everything subscribed to iMsgDeleteEntity is deleted.
        // The repeated test is probably an inlined list helper.
        MsgList* null = g_nullMsgList;
        MsgList* list = s_msgDeleteEntity.m_list;
        if (list != null) {
            if (list != null) {
                MsgNode* node;
                while ((node = list->m_next) != list) {
                    delete node->m_handler;
                }
            }
        }
    }
}

// 0x802E9190
void Game_RegisterSystemMsgs() {
    Msg_Register(&s_msgSetRunningMode, k_iMsgSetRunningMode, NULL);
    Msg_Register(&s_msgSetPausedMode, k_iMsgSetPausedMode, NULL);
    Msg_Register(&s_msgSetFrozenMode, k_iMsgSetFrozenMode, NULL);
    Msg_Register(&s_msgRunningPreTick, k_iMsgRunningPreTick, NULL);
    Msg_Register(&s_msgRunningTick, k_iMsgRunningTick, s_typeRwUInt32);
    Msg_Register(&s_msgRunningPostTick, k_iMsgRunningPostTick, NULL);
    Msg_Register(&s_msgPausedPreTick, k_iMsgPausedPreTick, NULL);
    Msg_Register(&s_msgPausedTick, k_iMsgPausedTick, s_typeRwUInt32);
    Msg_Register(&s_msgPausedPostTick, k_iMsgPausedPostTick, NULL);
    Msg_Register(&s_msgGSCRunningPreTick, k_iMsgGSCRunningPreTick, NULL);
    Msg_Register(&s_msgGSCRunningTick, k_iMsgGSCRunningTick, s_typeRwUInt32);
    Msg_Register(&s_msgGSCRunningPostTick, k_iMsgGSCRunningPostTick, NULL);
    Msg_Register(&s_msgGSCPausedPreTick, k_iMsgGSCPausedPreTick, NULL);
    Msg_Register(&s_msgGSCPausedTick, k_iMsgGSCPausedTick, s_typeRwUInt32);
    Msg_Register(&s_msgGSCPausedPostTick, k_iMsgGSCPausedPostTick, NULL);
}

// 0x802E97C4
void Game_Nop() {}

// 0x802E97C8
void Game_RegisterRenderMsgs() {
    Msg_Register(&s_msgDoRender, k_iMsgDoRender, s_typeRwCamera);
    Msg_Register(&s_msgDoRenderDirectorsCamera, k_iMsgDoRenderDirectorsCamera, s_typeRwCamera);
    Msg_Register(&s_msgPreShowRaster, k_iMsgPreShowRaster, s_typeRwCamera);
}

// 0x802F2CE4
void GameClient::Tick() { Game_Tick(); }

// 0x802F2CE8
void GameClient::SkipFrames(bool skip) {
    if (skip) {
        s_framesToSkip = 5;
    }
    s_drawEnabled = false;
}

// 0x802F2D04
void GameClient::Render() {
    if (s_framesToSkip) {
        s_drawEnabled = --s_framesToSkip == 0;
        return;
    }
    if (s_drawEnabled) {
        Game_DrawFrame();
    }
}
