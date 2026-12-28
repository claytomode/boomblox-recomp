/*
 * boomblox.h: named addresses, layouts and typed accessors for Boom Blox
 * (USA, RBKE69, revision 0) mods built on ModernGekko.
 *
 * Every address here is in symbols/RBKE69.txt under the name in its
 * "sym:" comment; tools/re/check_sdk.py checks that they agree. Each item
 * carries the tag of its source: [V] verified (disassembly or a running
 * game), [I] inferred. See docs/tools.md for the tool classes and
 * docs/throw-mod-design.md for the throw.
 *
 * Guest objects are big-endian structures in emulated memory, so they are
 * not mapped onto C structs. A guest pointer is wrapped in a one-field
 * struct per class (BBTool, BBThrowTool, ...) so the compiler catches a
 * pointer of one class passed where another is expected; fields are read
 * through the accessors below, which go through moderngekko_mod_read.
 *
 * This file is part of boomblox-recomp, GPL-3.0-or-later.
 */
#ifndef BOOMBLOX_H
#define BOOMBLOX_H

#include "moderngekko/mod_abi.h"

#include <stdint.h>
#include <string.h>

#define BB_GAME_ID "RBKE69"

/* --- functions ------------------------------------------------------------ */

/* Throwing (docs/throw-mod-design.md). */
#define BB_FN_THROWTOOL_CTOR        0x80158E2Cu /* sym: PQRS::ThrowProjectileTool::ThrowProjectileTool [V] */
#define BB_FN_THROWTOOL_ON_PRESSED  0x80159370u /* sym: PQRS::ThrowProjectileTool::OnActivatePressed [V] vtable +0x4C */
#define BB_FN_THROWTOOL_ON_HELD     0x8015969Cu /* sym: PQRS::ThrowProjectileTool::OnActivateHeld [V] vtable +0x50 */
#define BB_FN_THROWTOOL_ON_RELEASED 0x80159920u /* sym: PQRS::ThrowProjectileTool::OnActivateReleased [V] vtable +0x54; r4 = cancel */
#define BB_FN_THROWTOOL_DTOR        0x80158FFCu /* sym: PQRS::ThrowProjectileTool::~ThrowProjectileTool [V] vtable slot 0 */
#define BB_FN_THROWTOOL_RENDER      0x8015A100u /* sym: PQRS::ThrowProjectileTool::Render [V] vtable +0x3C */
#define BB_FN_TOOL_CANCEL           0x8015B9C8u /* sym: Tool::Cancel [V] vtable +0x40 of every tool: Released with cancel set */
#define BB_FN_THROWTOOL_FEED        0x80159090u /* sym: PQRS::ThrowProjectileTool::FeedSamples [V] */
#define BB_FN_THROWTOOL_GET_GRADE   0x800F9A18u /* sym: PQRS::ThrowProjectileTool::GetGrade [V] */
#define BB_FN_TRACKER_RESET         0x801595D0u /* sym: ThrowStrengthTracker::Reset [V] */
#define BB_FN_TRACKER_UPDATE        0x8015A524u /* sym: ThrowStrengthTracker::Update [V] */
#define BB_FN_TRACKER_GET_PERCENT   0x8015A6A8u /* sym: ThrowStrengthTracker::GetPercent [V] f1 = clamp(clamped / divisor, 0, 1) */
#define BB_FN_PROCESSOR_CTOR        0x80158788u /* sym: ThrowProcessor::ThrowProcessor [V] */
#define BB_FN_PROCESSOR_FEED        0x801588B0u /* sym: PQRS::Game::ProjectileTool::ThrowProcessor::Feed [V] */
#define BB_FN_PROCESSOR_IS_VALID    0x80158ACCu /* sym: PQRS::Game::ProjectileTool::ThrowProcessor::IsValidThrow [V] (processor, params) */

/* Tools (docs/tools.md). */
#define BB_FN_TOOLDATA_CREATE_TOOL  0x80126878u /* sym: ToolData::CreateTool [V] picks the class by ToolData's class name */
#define BB_FN_TOOL_CTOR             0x8015AAACu /* sym: Tool::Tool [V] */
#define BB_FN_PROJECTILETOOL_CTOR   0x80156388u /* sym: PQRS::ProjectileTool::ProjectileTool [V] */

/* Blocks (docs/blocks.md). */
#define BB_FN_BLOCK_CREATE          0x8015EA70u /* sym: PQRS::Block::CreateBlock [V] r3 = subtype (BB_BLOCK_SUBTYPE_*) -> new block */
#define BB_FN_BLOCK_SPAWN           0x8015EB78u /* sym: Block::Spawn [V] r3 = reference (pointer to a pointer) to a BlockData; creates, inits and adds a block */
#define BB_FN_ARCHETYPE_LOAD        0x801040BCu /* sym: PQRS::BlockArchetype::Load [V] */
#define BB_FN_ARCHETYPE_GET_PROPERTY 0x80103260u /* sym: PQRS::BlockArchetype::GetProperty [V, matched] (arch, id, f32* out) -> bool */
#define BB_FN_ARCHETYPE_SET_PROPERTY 0x80103634u /* sym: PQRS::BlockArchetype::SetProperty [V, matched] (arch, id, f1 = value) */
#define BB_FN_ARCHETYPE_HAS_FLAG    0x80103238u /* sym: PQRS::BlockArchetype::HasFlag [V, matched] (arch, mask) -> bool */

/* Memory and game loop. */
#define BB_FN_OPERATOR_NEW          0x802E8848u /* sym: operator_new_tagged [V] r3 = size, r4 = "...::HeapMem" tag */
#define BB_FN_OPERATOR_DELETE       0x802E86D8u /* sym: operator_delete [V] */
#define BB_FN_GET_REFRESH_HZ        0x800B9B50u /* sym: GetRefreshHz [V, matched] -> f1 = g_refreshHz */
#define BB_FN_GET_TICK_SECONDS      0x8013D7E0u /* sym: GetTickSeconds [V, matched] -> f1 = 1 / g_refreshHz */
#define BB_FN_GET_TICK_MS           0x8013D808u /* sym: GetTickMs [V, matched] -> f1 = GetTickSeconds() * 1000 */
#define BB_FN_SCHEDULER_UPDATE      0x802A5040u /* sym: Scheduler_Update [V] docs/framerate.md */
#define BB_FN_GAME_TICK             0x802E90C0u /* sym: Game_Tick [V] docs/framerate.md */

/* --- globals -------------------------------------------------------------- */

#define BB_G_REFRESH_HZ   0x805E4D64u /* sym: g_refreshHz [V] f32, 59.94 or 50 */
#define BB_G_LEVEL        0x805E40F4u /* sym: g_level [V] the running level's session object, 0 outside gameplay */
#define BB_G_MENU_PANEL   0x805E4120u /* sym: g_menuPanel [V] u8, 1 while a level card or the pause menu is up */

/* --- vtables: a guest object is of a class when its first word is this ---- */

#define BB_VT_TOOL                0x80584E68u /* sym: Tool::vtable [V] 43 slots */
#define BB_VT_PROJECTILE_TOOL     0x80583DE8u /* sym: ProjectileTool::vtable [V] 45 slots, base Tool */
#define BB_VT_THROW_TOOL          0x80583890u /* sym: PQRS::ThrowProjectileTool::vtable [V] base ProjectileTool */
#define BB_VT_HOSE_TOOL           0x805830E8u /* sym: HoseTool::vtable [V] base ProjectileTool */
#define BB_VT_HAMMER_TOOL         0x805831A4u /* sym: HammerTool::vtable [V] base ProjectileTool */
#define BB_VT_BEAM_TOOL           0x80583F70u /* sym: BeamTool::vtable [V] base Tool */
#define BB_VT_BUILD_TOOL          0x80583314u /* sym: BuildTool::vtable [V] base Tool */
#define BB_VT_CONSTRAINT_TOOL     0x80583958u /* sym: ConstraintTool::vtable [V] base Tool */
#define BB_VT_COLOR_WHEEL_TOOL    0x80583260u /* sym: ColorWheelTool::vtable [V] base Tool */

#define BB_VT_BLOCK               0x80584FF8u /* sym: Block::vtable [V] 57 slots, 0x110 bytes */
#define BB_VT_MOBILE_BLOCK        0x805843E0u /* sym: MobileBlock::vtable [V] 0x120 bytes, base Block */
#define BB_VT_GOAL_BLOCK          0x80582930u /* sym: GoalBlock::vtable [V] 0x120 bytes, base MobileBlock */
#define BB_VT_VANISH_BLOCK        0x805842ECu /* sym: VanishBlock::vtable [V] 0x130 bytes, base MobileBlock */
#define BB_VT_FLOAT_BLOCK         0x805841D8u /* sym: FloatBlock::vtable [V] 0x120 bytes, base MobileBlock */
#define BB_VT_FIREWORK_BLOCK      0x805840E8u /* sym: FireworkBlock::vtable [V] 0x130 bytes, base MobileBlock */

/* --- layouts (byte offsets) ----------------------------------------------- */

/* Tool (base of every tool; at least 0x27E bytes). */
#define BB_TOOL_VTABLE          0x000 /* [V] */
#define BB_TOOL_CONTROLLER      0x044 /* [V] -> +0x8 -> +0xC -> controller state (BB_CTRL_*) */
#define BB_TOOL_DATA            0x060 /* [V] ToolData* (BB_TOOLDATA_*) */
#define BB_TOOL_TARGET_POS      0x250 /* [V] vector set by Tool::Tool, written by the throw tool on press (locked target position [I]) */
#define BB_TOOL_ENABLED_FLAGS   0x274 /* [I] bytes at 0x274/0x275/0x27C/0x27D, read by most slots */
/* Tool fields from the matched decomp (decomp/include/tools.h, decomp/notes/tools.md). */
#define BB_TOOL_ENABLED         0x274 /* [V] u8, 1 while the activate button is down */
#define BB_TOOL_BUSY            0x275 /* [V] u8, set by UpdateBusy */
#define BB_TOOL_CHARGES         0x278 /* [V] s32, uses left; 0 = refuses ("throw failed"), BB_TOOL_CHARGES_UNLIMITED = never decremented */
#define BB_TOOL_CHARGES_UNLIMITED 0x7FFFFFFF
#define BB_TOOL_RECENTLY_FIRED  0x27D /* [V] u8, set by OnFired */

/* Controller state reached from BB_TOOL_CONTROLLER. */
#define BB_CTRL_BUTTONS         0x054 /* [V] u16, WPAD bits (BB_WPAD_*) */
#define BB_WPAD_BUTTON_B        0x0400u
#define BB_WPAD_BUTTON_A        0x0800u

/* ProjectileTool : Tool (0x2C0 bytes; HoseTool is the same size). */
#define BB_PTOOL_PROJECTILES    0x280 /* [V] Projectile*[4], one per grade slot (SpawnProjectiles) */
#define BB_PTOOL_STATE          0x2A4 /* [V] u8, m_charging: BeginCharge sets it, Released clears it; drives rumble */
#define BB_PTOOL_TARGET         0x2A8 /* [V] ProjectileOwner* (0x44 bytes), built by Init; old name kept for existing mods */

/* ThrowProjectileTool : ProjectileTool (0x340 bytes) [V]. */
#define BB_THROWTOOL_TRACKER    0x2B8 /* [V] embedded strength tracker (BB_TRACKER_*) */
#define BB_THROWTOOL_LOCKED     0x2F8 /* [V] u8, 1 while a target is locked */
#define BB_THROWTOOL_GRADE      0x2FC /* [V] s32, grade of the last throw: -1 none, 0 light .. 3 perfect */
#define BB_THROWTOOL_FLAGS      0x300 /* [V] u32, bit 0 changes several virtual answers (slots 28, 33, 41) */
#define BB_THROWTOOL_PROCESSOR  0x304 /* [V] ThrowProcessor* (0x100 bytes) */
#define BB_THROWTOOL_EFFECT     0x308 /* [V] effect index used by Render, 4 after construction */

/* Strength tracker, embedded at BB_THROWTOOL_TRACKER [V]. */
#define BB_TRACKER_RATIO        0x0   /* f32, raw / max_throw_strength */
#define BB_TRACKER_PEAK         0x4   /* f32 */
#define BB_TRACKER_CLAMPED      0x8   /* f32 */
#define BB_TRACKER_DIVISOR      0xC   /* f32, clamp_max */

/* ThrowProcessor (0x100 bytes) [V]. */
#define BB_PROCESSOR_SWING      0x050 /* swing state machine (state at +0, phase at +0x44) */
#define BB_PROCESSOR_LAST_Z     0x068 /* f32, z acceleration of the last sample */

/* ToolData (PQRS::Data::ToolData, 0x144 bytes), one per tool definition. */
#define BB_TOOLDATA_NAME        0x008 /* [V] string object, word 0 = text pointer: "Normal", "Bomb", "Laser", ... */
#define BB_TOOLDATA_CLASS       0x01C /* [V] string object, word 0 = text pointer, word 4 = end: "ThrowProjectileTool", ... */
#define BB_TOOLDATA_THROW_PARAMS 0x13C /* [V] ThrowParams* (BB_PARAMS_*) */

/* ThrowParams (0x40 bytes, all f32) [V]. */
#define BB_PARAMS_START_TRACK_ACC_MAG_THRESHOLD 0x00
#define BB_PARAMS_MIN_TAN_ACC_RECORD            0x04
#define BB_PARAMS_MIN_THROW_CENT_THRESHOLD      0x08
#define BB_PARAMS_TRACKING_TO_FALLOFF_MAG_DEADZONE 0x0C
#define BB_PARAMS_FALLOFF_TO_TRACKING_MAG_DEADZONE 0x10
#define BB_PARAMS_MAX_THROW_STRENGTH            0x14
#define BB_PARAMS_CLAMP_MIN_STRENGTH_PERCENT    0x18
#define BB_PARAMS_CLAMP_MAX_STRENGTH_PERCENT    0x1C
#define BB_PARAMS_MIN_STRENGTH_PERCENT_TO_FIRE  0x20
#define BB_PARAMS_STRENGTH_SCALE                0x24
#define BB_PARAMS_MIN_PERCENT_LIGHT             0x28
#define BB_PARAMS_PERCENT_MED_THRESHOLD         0x2C
#define BB_PARAMS_PERCENT_HEAVY_THRESHOLD       0x30
#define BB_PARAMS_PERCENT_PERFECT_THRESHOLD     0x34
#define BB_PARAMS_MIN_FIRE_RUMBLE_AFTERSHOCK_SECONDS 0x38
#define BB_PARAMS_ADD_FIRE_RUMBLE_AFTERSHOCK_BY_STRENGTH_PERCENT_SECONDS 0x3C

/* Grades stored at BB_THROWTOOL_GRADE. */
enum { BB_GRADE_NONE = -1, BB_GRADE_LIGHT = 0, BB_GRADE_MEDIUM = 1, BB_GRADE_HEAVY = 2, BB_GRADE_PERFECT = 3 };

/* BlockArchetype (PQRS::BlockArchetype), the shared definition of a block kind [V]. */
#define BB_ARCH_MASS            0x08  /* f32 */
#define BB_ARCH_FRICTION        0x0C  /* f32 */
#define BB_ARCH_RESTITUTION     0x10  /* f32 */
#define BB_ARCH_SUBTYPE         0x14  /* s32, BB_BLOCK_SUBTYPE_*: the class CreateBlock builds */
#define BB_ARCH_GROUP           0x18
#define BB_ARCH_COLOR           0x1C
#define BB_ARCH_FLAGS           0x20  /* u32, BB_BLOCK_FLAG_* */
#define BB_ARCH_IMPACT_VFX_HASH 0x28
#define BB_ARCH_PROPERTIES      0x2C  /* map: property id (BB_BLOCK_PROP_*) -> f32 */

/* Subtypes, named by the class CreateBlock builds for them [V]; 5 and 10 build nothing. */
enum {
    BB_BLOCK_SUBTYPE_MOBILE = 0, BB_BLOCK_SUBTYPE_BLOCK = 1, BB_BLOCK_SUBTYPE_GOAL = 2,
    BB_BLOCK_SUBTYPE_MOBILE_3 = 3, BB_BLOCK_SUBTYPE_VANISH = 4, BB_BLOCK_SUBTYPE_MOBILE_6 = 6,
    BB_BLOCK_SUBTYPE_MOBILE_7 = 7, BB_BLOCK_SUBTYPE_MOBILE_8 = 8, BB_BLOCK_SUBTYPE_FLOAT = 9,
    BB_BLOCK_SUBTYPE_FIREWORK = 11
};

/* Flag bits at BB_ARCH_FLAGS, named by the level-file keys that set them [V]. */
#define BB_BLOCK_FLAG_TRANSPARENT        0x00001u
#define BB_BLOCK_FLAG_NO_COLLIDE         0x00002u
#define BB_BLOCK_FLAG_UNTOUCHABLE        0x00004u
#define BB_BLOCK_FLAG_IMMOBILE           0x00008u
#define BB_BLOCK_FLAG_SHOW_ON_HIT        0x00010u
#define BB_BLOCK_FLAG_DONT_SHOW_SCORE    0x00020u
#define BB_BLOCK_FLAG_USE_DEFAULT_COLOR  0x00040u
#define BB_BLOCK_FLAG_USE_LETTERS        0x00080u
#define BB_BLOCK_FLAG_USE_HAVOK_SPHERE   0x00100u
#define BB_BLOCK_FLAG_SHATTERS           0x00200u
#define BB_BLOCK_FLAG_SWITCH_ROCK_TO_GOLD 0x00400u
#define BB_BLOCK_FLAG_USE_ALT_MODEL      0x00800u
#define BB_BLOCK_FLAG_INVISIBLE          0x01000u
#define BB_BLOCK_FLAG_GRAB_THROUGH       0x02000u
#define BB_BLOCK_FLAG_GRAB_BY_MII        0x04000u
#define BB_BLOCK_FLAG_SKINNY             0x08000u
#define BB_BLOCK_FLAG_CONSTRAIN_X        0x10000u
#define BB_BLOCK_FLAG_CONSTRAIN_Y        0x20000u
#define BB_BLOCK_FLAG_CONSTRAIN_Z        0x40000u

/* Property ids in the BB_ARCH_PROPERTIES map, named by their level-file keys [V]. */
enum {
    BB_BLOCK_PROP_BOMB_STRENGTH = 0x00, BB_BLOCK_PROP_RESPAWN_TIME = 0x01, BB_BLOCK_PROP_SCORE = 0x02,
    BB_BLOCK_PROP_RAND_SCORE_LOW = 0x03, BB_BLOCK_PROP_RAND_SCORE_HIGH = 0x04, BB_BLOCK_PROP_VANISH_INDEX = 0x05,
    BB_BLOCK_PROP_VANISH_HITS = 0x06, BB_BLOCK_PROP_NUKE_INDEX = 0x07, BB_BLOCK_PROP_GOAL_TYPE = 0x08,
    BB_BLOCK_PROP_TOUCHABLE_INDEX = 0x09, BB_BLOCK_PROP_FIREWORK_LAUNCH_STRENGTH = 0x0D,
    BB_BLOCK_PROP_OWNER_LOCKED = 0x0E, BB_BLOCK_PROP_DOMINATION_TYPE = 0x0F,
    BB_BLOCK_PROP_FORTIFICATION_TYPE = 0x10, BB_BLOCK_PROP_GOAL_VOLUME_MULTIPLIER_ID = 0x12
};

/* --- typed guest pointers -------------------------------------------------- */

typedef struct { uint32_t addr; } BBTool;
typedef struct { uint32_t addr; } BBThrowTool;
typedef struct { uint32_t addr; } BBTracker;
typedef struct { uint32_t addr; } BBProcessor;
typedef struct { uint32_t addr; } BBToolData;
typedef struct { uint32_t addr; } BBThrowParams;
typedef struct { uint32_t addr; } BBBlock;
typedef struct { uint32_t addr; } BBArchetype;

/* --- raw access ------------------------------------------------------------ */

static inline uint32_t bb_u32(CPUState* s, uint32_t a) { return (uint32_t)moderngekko_mod_read(s, a, 4); }
static inline uint16_t bb_u16(CPUState* s, uint32_t a) { return (uint16_t)moderngekko_mod_read(s, a, 2); }
static inline uint8_t bb_u8(CPUState* s, uint32_t a) { return (uint8_t)moderngekko_mod_read(s, a, 1); }

static inline float bb_f32(CPUState* s, uint32_t a)
{
    uint32_t bits = bb_u32(s, a);
    float v;
    memcpy(&v, &bits, sizeof v);
    return v;
}

static inline void bb_set_u32(CPUState* s, uint32_t a, uint32_t v) { moderngekko_mod_write(s, a, v, 4); }

static inline void bb_set_f32(CPUState* s, uint32_t a, float v)
{
    uint32_t bits;
    memcpy(&bits, &v, sizeof bits);
    moderngekko_mod_write(s, a, bits, 4);
}

/* Copy a NUL-terminated guest string into buf (always terminated). */
static inline void bb_str(CPUState* s, uint32_t a, char* buf, size_t size)
{
    size_t i = 0;
    if (size == 0)
        return;
    for (; a && i + 1 < size; i++) {
        char c = (char)bb_u8(s, a + (uint32_t)i);
        if (!c)
            break;
        buf[i] = c;
    }
    buf[i] = 0;
}

/* --- calling convention helpers -------------------------------------------- */

/* Argument n (0-based) of a hooked or patched function, as a typed pointer. */
#define BB_ARG(type, state, n) ((type){ moderngekko_mod_arg_u32((state), (n)) })

/* Return a single-precision float from a patched function (f1, then blr). */
static inline void bb_return_f32(CPUState* s, double value)
{
    float single = (float)value;
    s->fpr[1] = single;
    s->ps1[1] = single;
    s->pc = s->lr;
}

/* --- calling game functions (host ABI 3+) ------------------------------------ */

/* Call bb_init(api) from on_load once (per source file that calls game code).
 * Then, inside a patch, hook or callback, with the CPUState* the mod was given:
 *
 *     bb_call2(s, BB_FN_ARCHETYPE_HAS_FLAG, arch.addr, BB_BLOCK_FLAG_IMMOBILE)
 *
 * calls the game's own (recompiled) function and returns its r3. Float arguments
 * go in with bb_set_farg first; a float result is bb_result_f32(s) afterwards.
 * Like a `bl`, the call may change volatile registers (r0, r3-r12, f0-f13, cr,
 * ctr): read your own arguments before calling. lr and pc are kept, so a patch
 * still returns normally afterwards.
 *
 * bb_call_original does the same but skips mod patches and hooks at that address,
 * so a patch can call the function it replaces (only on entry: if the original
 * branches back to its own start, the patch runs again).
 *
 * Exceptions inside the callee are handled by the game's own handlers, as in normal
 * play. Do not call functions that wait (threads, DVD, VI retrace, GX drain) or
 * enable interrupts: the host delivers none during a call, and a call that does not
 * return is abandoned after about 1.4 s of guest time or 2 s of wall time. A call
 * fails (returns 0 and sets bb_call_failed, which stays set until you clear it) when
 * the host is older than ABI 3, when it is not made on the CPU thread with the state
 * the mod was given, when nesting is deeper than 64, or when it is abandoned. After
 * an abandoned call the registers in CPUState are as before it; memory changes the
 * callee made stay. */
#if defined(__GNUC__) || defined(__clang__)
#define BB_MAYBE_UNUSED __attribute__((unused))
#else
#define BB_MAYBE_UNUSED
#endif
static const ModernGekkoModHostApi* bb_host_api BB_MAYBE_UNUSED;
static int bb_call_failed BB_MAYBE_UNUSED;   /* sticky: reset it yourself */

static inline void bb_init(const ModernGekkoModHostApi* api) { bb_host_api = api; }

static inline int bb_can_call(void)
{
    return bb_host_api && bb_host_api->abi_version >= 3u && bb_host_api->call_guest;
}

static inline uint32_t bb_call_with(CPUState* s, uint32_t fn, uint32_t flags)
{
    if (!bb_can_call() || !bb_host_api->call_guest(bb_host_api->user_data, s, fn, flags)) {
        bb_call_failed = 1;
        return 0u;
    }
    return s->gpr[3];
}

static inline uint32_t bb_call(CPUState* s, uint32_t fn) { return bb_call_with(s, fn, 0u); }
static inline uint32_t bb_call_original(CPUState* s, uint32_t fn)
{
    return bb_call_with(s, fn, MODERNGEKKO_GUEST_CALL_ORIGINAL);
}
static inline uint32_t bb_call1(CPUState* s, uint32_t fn, uint32_t a0)
{
    s->gpr[3] = a0;
    return bb_call(s, fn);
}
static inline uint32_t bb_call2(CPUState* s, uint32_t fn, uint32_t a0, uint32_t a1)
{
    s->gpr[3] = a0; s->gpr[4] = a1;
    return bb_call(s, fn);
}
static inline uint32_t bb_call3(CPUState* s, uint32_t fn, uint32_t a0, uint32_t a1, uint32_t a2)
{
    s->gpr[3] = a0; s->gpr[4] = a1; s->gpr[5] = a2;
    return bb_call(s, fn);
}
static inline uint32_t bb_call4(CPUState* s, uint32_t fn, uint32_t a0, uint32_t a1, uint32_t a2,
                                uint32_t a3)
{
    s->gpr[3] = a0; s->gpr[4] = a1; s->gpr[5] = a2; s->gpr[6] = a3;
    return bb_call(s, fn);
}

/* Float argument n (0-based: f1, f2, ...) for the next call, as a single. */
static inline void bb_set_farg(CPUState* s, unsigned n, double value)
{
    float single = (float)value;
    if (n >= 8u)
        return;                                  /* only f1-f8 carry arguments */
    s->fpr[1 + n] = single;
    s->ps1[1 + n] = single;
}

/* The float result (f1) of the last call. */
static inline float bb_result_f32(CPUState* s) { return (float)s->fpr[1]; }

/* Call a virtual function: slot is the byte offset in the vtable (vtable + slot
 * holds the function address), obj goes in r3. */
static inline uint32_t bb_call_virtual1(CPUState* s, uint32_t obj, uint32_t slot)
{
    uint32_t fn = obj ? bb_u32(s, bb_u32(s, obj) + slot) : 0u;
    if (!fn) {
        bb_call_failed = 1;
        return 0u;
    }
    return bb_call1(s, fn, obj);
}

/* --- typed accessors -------------------------------------------------------- */

static inline uint32_t bb_vtable(CPUState* s, uint32_t obj) { return obj ? bb_u32(s, obj) : 0; }

/* A tool is a ThrowProjectileTool when its vtable says so. */
static inline int bb_tool_is_throw(CPUState* s, BBTool t) { return bb_vtable(s, t.addr) == BB_VT_THROW_TOOL; }
static inline BBThrowTool bb_as_throw_tool(BBTool t) { return (BBThrowTool){ t.addr }; }
static inline BBTool bb_throw_tool_base(BBThrowTool t) { return (BBTool){ t.addr }; }

static inline BBToolData bb_tool_data(CPUState* s, BBTool t) { return (BBToolData){ bb_u32(s, t.addr + BB_TOOL_DATA) }; }

/* Held Wii Remote buttons of the controller driving this tool (0 if none). */
static inline uint16_t bb_tool_buttons(CPUState* s, BBTool t)
{
    uint32_t p = bb_u32(s, t.addr + BB_TOOL_CONTROLLER);
    if (p)
        p = bb_u32(s, p + 0x8u);
    if (p)
        p = bb_u32(s, p + 0xCu);
    return p ? bb_u16(s, p + BB_CTRL_BUTTONS) : 0;
}

static inline void bb_tooldata_name(CPUState* s, BBToolData d, char* buf, size_t size)
{
    bb_str(s, d.addr ? bb_u32(s, d.addr + BB_TOOLDATA_NAME) : 0, buf, size);
}

static inline void bb_tooldata_class(CPUState* s, BBToolData d, char* buf, size_t size)
{
    bb_str(s, d.addr ? bb_u32(s, d.addr + BB_TOOLDATA_CLASS) : 0, buf, size);
}

static inline BBThrowParams bb_tooldata_throw_params(CPUState* s, BBToolData d)
{
    return (BBThrowParams){ d.addr ? bb_u32(s, d.addr + BB_TOOLDATA_THROW_PARAMS) : 0 };
}

static inline float bb_params_f32(CPUState* s, BBThrowParams p, uint32_t field) { return bb_f32(s, p.addr + field); }

static inline int32_t bb_throw_tool_grade(CPUState* s, BBThrowTool t) { return (int32_t)bb_u32(s, t.addr + BB_THROWTOOL_GRADE); }
static inline int bb_throw_tool_locked(CPUState* s, BBThrowTool t) { return bb_u8(s, t.addr + BB_THROWTOOL_LOCKED) != 0; }
static inline BBTracker bb_throw_tool_tracker(BBThrowTool t) { return (BBTracker){ t.addr + BB_THROWTOOL_TRACKER }; }
static inline BBProcessor bb_throw_tool_processor(CPUState* s, BBThrowTool t) { return (BBProcessor){ bb_u32(s, t.addr + BB_THROWTOOL_PROCESSOR) }; }

/* The game's own strength percent: clamp(clamped / divisor, 0, 1); NaN stays NaN. */
static inline double bb_tracker_percent(CPUState* s, BBTracker k)
{
    double v = (double)bb_f32(s, k.addr + BB_TRACKER_CLAMPED) / (double)bb_f32(s, k.addr + BB_TRACKER_DIVISOR);
    if (v > 1.0)
        v = 1.0;
    if (v < 0.0)
        v = 0.0;
    return v;
}

/* The game's own valid-swing check: |last z| >= min_throw_cent_threshold. */
static inline int bb_processor_is_valid(CPUState* s, BBProcessor p, BBThrowParams params)
{
    float z = bb_f32(s, p.addr + BB_PROCESSOR_LAST_Z);
    if (z < 0.0f)
        z = -z;
    return z >= bb_params_f32(s, params, BB_PARAMS_MIN_THROW_CENT_THRESHOLD);
}

/* Blocks: every block's vtable is one of the six BB_VT_*BLOCK. */
static inline int bb_is_block(CPUState* s, uint32_t obj)
{
    uint32_t v = bb_vtable(s, obj);
    return v == BB_VT_BLOCK || v == BB_VT_MOBILE_BLOCK || v == BB_VT_GOAL_BLOCK || v == BB_VT_VANISH_BLOCK ||
           v == BB_VT_FLOAT_BLOCK || v == BB_VT_FIREWORK_BLOCK;
}

static inline uint32_t bb_archetype_flags(CPUState* s, BBArchetype a) { return bb_u32(s, a.addr + BB_ARCH_FLAGS); }
static inline int32_t bb_archetype_subtype(CPUState* s, BBArchetype a) { return (int32_t)bb_u32(s, a.addr + BB_ARCH_SUBTYPE); }
static inline float bb_archetype_mass(CPUState* s, BBArchetype a) { return bb_f32(s, a.addr + BB_ARCH_MASS); }

#endif /* BOOMBLOX_H */
