/* mods/sdk/boomblox.h accessors over a fake guest memory.
 *
 * The mod ABI reads guest memory through CPUState.external_read (and writes
 * through external_write); here they are backed by a small big-endian array,
 * so every accessor runs exactly as it does in a mod. */
#include "check.h"
#include "boomblox.h"

#include <string.h>

#define BASE 0x80400000u
#define MEM_SIZE 0x10000u
static uint8_t g_mem[MEM_SIZE];
static CPUState g_cpu;
static int g_bad_reads;

static uint64_t fake_read(CPUState* cpu, uint32_t addr, uint8_t size)
{
    (void)cpu;
    if (addr < BASE || addr + size > BASE + MEM_SIZE) {
        g_bad_reads++;
        return 0;
    }
    uint64_t v = 0;
    for (uint8_t i = 0; i < size; i++)
        v = (v << 8) | g_mem[addr - BASE + i];
    return v;
}

static void fake_write(CPUState* cpu, uint32_t addr, uint64_t value, uint8_t size)
{
    (void)cpu;
    for (int i = size - 1; i >= 0; i--, value >>= 8)
        g_mem[addr - BASE + (uint32_t)i] = (uint8_t)value;
}

static void put32(uint32_t addr, uint32_t v) { fake_write(&g_cpu, addr, v, 4); }
static void put16(uint32_t addr, uint16_t v) { fake_write(&g_cpu, addr, v, 2); }
static void putf(uint32_t addr, float f)
{
    uint32_t bits;
    memcpy(&bits, &f, 4);
    put32(addr, bits);
}

static void reset(void)
{
    memset(g_mem, 0, sizeof g_mem);
    memset(&g_cpu, 0, sizeof g_cpu);
    g_cpu.external_read = fake_read;
    g_cpu.external_write = fake_write;
    g_bad_reads = 0;
}

static void test_raw_access(void)
{
    reset();
    put32(BASE + 0x10, 0x11223344u);
    CHECK(bb_u32(&g_cpu, BASE + 0x10) == 0x11223344u);
    CHECK(bb_u16(&g_cpu, BASE + 0x10) == 0x1122u);
    CHECK(bb_u8(&g_cpu, BASE + 0x13) == 0x44u);
    putf(BASE + 0x20, -2.5f);
    CHECK(bb_f32(&g_cpu, BASE + 0x20) == -2.5f);
    bb_set_u32(&g_cpu, BASE + 0x30, 0xCAFEF00Du);
    CHECK(g_mem[0x30] == 0xCA && g_mem[0x33] == 0x0D);
    bb_set_f32(&g_cpu, BASE + 0x40, 0.75f);
    CHECK(bb_f32(&g_cpu, BASE + 0x40) == 0.75f);

    /* No reader installed: reads give 0 instead of crashing. */
    CPUState none;
    memset(&none, 0, sizeof none);
    CHECK(bb_u32(&none, BASE) == 0);
    CHECK(g_bad_reads == 0);
}

static void test_strings(void)
{
    reset();
    memcpy(g_mem + 0x100, "Bomb", 5);
    char buf[16];
    bb_str(&g_cpu, BASE + 0x100, buf, sizeof buf);
    CHECK(strcmp(buf, "Bomb") == 0);
    bb_str(&g_cpu, BASE + 0x100, buf, 3);              /* truncated, still terminated */
    CHECK(strcmp(buf, "Bo") == 0);
    bb_str(&g_cpu, 0, buf, sizeof buf);                /* null guest pointer */
    CHECK(buf[0] == 0);
    buf[0] = 'x';
    bb_str(&g_cpu, BASE + 0x100, buf, 0);              /* no room: untouched */
    CHECK(buf[0] == 'x');

    /* Tool data: +BB_TOOLDATA_NAME holds a string object whose word 0 is the text. */
    uint32_t data = BASE + 0x200;
    put32(data + BB_TOOLDATA_NAME, BASE + 0x100);
    bb_tooldata_name(&g_cpu, (BBToolData){ data }, buf, sizeof buf);
    CHECK(strcmp(buf, "Bomb") == 0);
    bb_tooldata_name(&g_cpu, (BBToolData){ 0 }, buf, sizeof buf);
    CHECK(buf[0] == 0);
    CHECK(g_bad_reads == 0);
}

static void test_tool_buttons(void)
{
    reset();
    uint32_t tool = BASE + 0x1000, a = BASE + 0x2000, b = BASE + 0x3000, ctrl = BASE + 0x4000;
    put32(tool + BB_TOOL_CONTROLLER, a);
    put32(a + 0x8, b);
    put32(b + 0xC, ctrl);
    put16(ctrl + BB_CTRL_BUTTONS, BB_WPAD_BUTTON_B | 0x0800);
    CHECK(bb_tool_buttons(&g_cpu, (BBTool){ tool }) == (BB_WPAD_BUTTON_B | 0x0800));
    /* A null link anywhere in the chain gives no buttons and no stray reads. */
    put32(b + 0xC, 0);
    CHECK(bb_tool_buttons(&g_cpu, (BBTool){ tool }) == 0);
    put32(a + 0x8, 0);
    CHECK(bb_tool_buttons(&g_cpu, (BBTool){ tool }) == 0);
    put32(tool + BB_TOOL_CONTROLLER, 0);
    CHECK(bb_tool_buttons(&g_cpu, (BBTool){ tool }) == 0);
    CHECK(g_bad_reads == 0);
}

static void test_vtables(void)
{
    reset();
    uint32_t obj = BASE + 0x500;
    put32(obj, BB_VT_THROW_TOOL);
    CHECK(bb_tool_is_throw(&g_cpu, (BBTool){ obj }));
    CHECK(!bb_is_block(&g_cpu, obj));
    const uint32_t blocks[] = { BB_VT_BLOCK, BB_VT_MOBILE_BLOCK, BB_VT_GOAL_BLOCK,
                                BB_VT_VANISH_BLOCK, BB_VT_FLOAT_BLOCK, BB_VT_FIREWORK_BLOCK };
    for (size_t i = 0; i < sizeof blocks / sizeof blocks[0]; i++) {
        put32(obj, blocks[i]);
        CHECK(bb_is_block(&g_cpu, obj));
        CHECK(!bb_tool_is_throw(&g_cpu, (BBTool){ obj }));
    }
    CHECK(bb_vtable(&g_cpu, 0) == 0);                  /* null object: no read */
    CHECK(!bb_is_block(&g_cpu, 0));
    CHECK(g_bad_reads == 0);
}

static void test_tracker_percent(void)
{
    reset();
    uint32_t tool = BASE + 0x800;
    BBTracker k = bb_throw_tool_tracker((BBThrowTool){ tool });
    CHECK(k.addr == tool + BB_THROWTOOL_TRACKER);
    putf(k.addr + BB_TRACKER_DIVISOR, 4.0f);
    putf(k.addr + BB_TRACKER_CLAMPED, 1.0f);
    CHECK_NEAR(bb_tracker_percent(&g_cpu, k), 0.25);
    putf(k.addr + BB_TRACKER_CLAMPED, 9.0f);
    CHECK_NEAR(bb_tracker_percent(&g_cpu, k), 1.0);    /* clamped high */
    putf(k.addr + BB_TRACKER_CLAMPED, -1.0f);
    CHECK_NEAR(bb_tracker_percent(&g_cpu, k), 0.0);    /* clamped low */
    putf(k.addr + BB_TRACKER_CLAMPED, 0.0f);
    putf(k.addr + BB_TRACKER_DIVISOR, 0.0f);
    CHECK(isnan(bb_tracker_percent(&g_cpu, k)));       /* 0/0 stays NaN, as in the game */
}

static void test_processor_is_valid(void)
{
    reset();
    BBProcessor p = { BASE + 0x900 };
    BBThrowParams params = { BASE + 0xA00 };
    putf(params.addr + BB_PARAMS_MIN_THROW_CENT_THRESHOLD, 1.5f);
    putf(p.addr + BB_PROCESSOR_LAST_Z, 1.5f);
    CHECK(bb_processor_is_valid(&g_cpu, p, params));   /* equal counts */
    putf(p.addr + BB_PROCESSOR_LAST_Z, -2.0f);
    CHECK(bb_processor_is_valid(&g_cpu, p, params));   /* magnitude */
    putf(p.addr + BB_PROCESSOR_LAST_Z, 1.4f);
    CHECK(!bb_processor_is_valid(&g_cpu, p, params));
    putf(p.addr + BB_PROCESSOR_LAST_Z, -1.4f);
    CHECK(!bb_processor_is_valid(&g_cpu, p, params));
}

static void test_calling_convention(void)
{
    reset();
    g_cpu.gpr[3] = BASE + 0x10;
    g_cpu.gpr[4] = BASE + 0x20;
    CHECK(BB_ARG(BBTool, &g_cpu, 0).addr == BASE + 0x10);
    CHECK(BB_ARG(BBTracker, &g_cpu, 1).addr == BASE + 0x20);
    CHECK(BB_ARG(BBTool, &g_cpu, 9).addr == 0);        /* past the register args */

    g_cpu.lr = 0x80001234u;
    bb_return_f32(&g_cpu, 0.1);                         /* rounded to single precision */
    CHECK(g_cpu.fpr[1] == (double)0.1f && g_cpu.ps1[1] == (double)0.1f);
    CHECK(g_cpu.pc == 0x80001234u);
}

int main(void)
{
    test_raw_access();
    test_strings();
    test_tool_buttons();
    test_vtables();
    test_tracker_percent();
    test_processor_is_valid();
    test_calling_convention();
    return check_report();
}
