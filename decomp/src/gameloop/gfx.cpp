// ShaderCore renderer frame pacing (EA framework). The CPU throttles in Gfx_WaitFifo,
// a busy-wait with no sleep (docs/framerate.md).
#include "gameloop.h"

// 0x803577F0
void Gfx_SetSwapInterval(bool enable, int interval) {
    s_swapEnable = enable;
    s_swapInterval = interval;
}

// 0x8036CA30: spin until the next FIFO slot is free. Gives up after 10 retraces and
// aborts the frame.
void Gfx_WaitFifo() {
    bool timedOut = false;
    u32 start = s_retraceCount;
    while (s_fifoBusy[s_fifoWriteIndex % s_fifoCount] != 0) {
        if (!s_gxRunning) {
            break;
        }
        if (s_retraceCount - start > 10) {
            timedOut = true;
            break;
        }
    }
    if (timedOut) {
        GXAbortFrame();
    }
}
