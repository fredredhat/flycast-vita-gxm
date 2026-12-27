// SPDX-License-Identifier: GPL-2.0-or-later
// Flycast GXM41 ASM02. Bridge from the Flycast driver to decode.S.
#include "types.h"
#if FEAT_SHREC != DYNAREC_JIT || HOST_CPU != CPU_ARM
#error ASM02 requires the ARM32 JIT target
#endif
#include <cstddef>
#include <cstring>
#include <exception>
#include "hw/sh4/dyna/ngen.h"
#include "hw/sh4/sh4_opcode_list.h"
#include "hw/sh4/sh4_mem.h"
#include "hw/sh4/sh4_core.h"

#include "asm01_ops.h"

// Only GUI06's decoder.cpp is compiled with the private entry point name.
bool dec_DecodeBlockGUI06(RuntimeBlockInfo *, u32);

namespace {
static_assert(sizeof(void *) == 4, "ASM02 requires AAPCS32");
static_assert(sizeof(shil_opcode) == 224 && sizeof(shil_param) == 40 &&
              sizeof(shilop) == 4 && sizeof(shil_param_type) == 4 &&
              sizeof(Sh4RegType) == 4, "ASM02 requires GUI06 SHIL and -fno-short-enums");
#define CHECK_OFFSET(T, field, bytes) static_assert(offsetof(T, field) == bytes, #T "." #field)
CHECK_OFFSET(shil_param, _imm, 0);
CHECK_OFFSET(shil_param, _reg, 0);
CHECK_OFFSET(shil_param, type, 4);
CHECK_OFFSET(shil_opcode, op, 0);
CHECK_OFFSET(shil_opcode, flags, 8);
CHECK_OFFSET(shil_opcode, rd, 16);
CHECK_OFFSET(shil_opcode, rd2, 56);
CHECK_OFFSET(shil_opcode, rs1, 96);
CHECK_OFFSET(shil_opcode, rs2, 136);
CHECK_OFFSET(shil_opcode, rs3, 176);
CHECK_OFFSET(shil_opcode, host_offs, 216);
CHECK_OFFSET(shil_opcode, guest_offs, 218);
CHECK_OFFSET(shil_opcode, delay_slot, 220);
#undef CHECK_OFFSET
static_assert(FMT_NULL == 0 && FMT_IMM == 1 && FMT_I32 == 2 && FMT_F32 == 3 &&
              FMT_F64 == 4 && FMT_V2 == 5 && FMT_V3 == 6 && FMT_V4 == 7 &&
              FMT_V8 == 8 && FMT_V16 == 9, "SHIL parameter type mismatch");
static_assert(BET_StaticJump == 0 && BET_StaticCall == 2 && BET_StaticIntr == 6 &&
              BET_DynamicJump == 8 && BET_DynamicCall == 10 && BET_DynamicRet == 12 &&
              BET_DynamicIntr == 14 && BET_Cond_0 == 16 && BET_Cond_1 == 17,
              "SHIL block end mismatch");


struct Front {
    shil_opcode *ops;
    u32 start, maxCycles;
    u32 (*fetch)(u32, Front *);
    u32 mode, mmu, flags, inDelay, count, branch, next, endType;
    u32 hasJcond, cycles, guestCount;
    sh4_opcodelistentry **descriptors;
    u32 hasFpu, codeSize, floatHack, disabled;
    u32 physical, skipIdle, knownIdle;
    float clockScale;
    u32 useDivMatcher;
    std::exception_ptr failure;
};
static_assert(offsetof(Front, mode) == 16 && offsetof(Front, descriptors) == 60 &&
              offsetof(Front, disabled) == 76 && offsetof(Front, clockScale) == 92 &&
              offsetof(Front, useDivMatcher) == 96,
              "ASM02 front-end ABI");
static_assert(offsetof(sh4_opcodelistentry, type) == 16 &&
              offsetof(sh4_opcodelistentry, LatencyCycles) == 25 &&
              offsetof(sh4_opcodelistentry, decode) == 40, "AAPCS32 opcode layout");
static_assert(ReadsPC == 1 && WritesPC == 2 && WritesFPSCR == 16 && UsesFPU == 2048,
              "opcode flags");
static_assert(reg_r0 == 0 && reg_fr_0 == 16 && reg_xf_0 == 32 && reg_r0_Bank == 48 &&
              reg_gbr == 56 && reg_ssr == 57 && reg_spc == 58 && reg_sgr == 59 &&
              reg_dbr == 60 && reg_vbr == 61 && reg_mach == 62 && reg_macl == 63 &&
              reg_pr == 64 && reg_fpul == 65 && reg_nextpc == 66 && reg_sr_status == 69 &&
              reg_sr_T == 70 && reg_old_fpscr == 71 && reg_fpscr == 72 &&
              reg_pc_dyn == 73 && reg_temp == 74 && reg_sr == 67 && sh4_reg_count == 75, "SH4 register IDs");
static_assert(DM_ReadSRF == 0 && DM_DIV0 == 12 && DM_NEGC == 14 && PRM_PC_D8_x2 == 0 &&
              PRM_GBR_D8_x4 == 36, "decoder metadata IDs");

extern "C" u32 asm01_decode(Front *);
extern "C" u32 asm01_cost(const Front *);

// Both the original decoder and this one run on the single SH4 CPU thread.
// Reuse scratch storage, then transfer only the populated SHIL entries.
shil_opcode scratch[512];
u32 fetchWord(u32 address, Front *state) noexcept
{
    try { return IReadMem16(address); }
    catch (...) { state->failure = std::current_exception(); return 0x10000; }
}

// GUI06 hashes used for optional idle detection.
const char idleHashes[] =
    ">:1:05:13B23363>:1:04:2E23A33B>:1:04:FB498832>:1:0A:50A249F9"
    ">:1:0A:B4E90338>:1:04:11578A16>:1:04:C281CC52"
    ">:1:07:0757DC10>:1:04:1476CC5E"
    ">:1:0D:8C2921FF>:1:04:B806EEE4>:1:08:0A37187A";
}

bool dec_DecodeBlock(RuntimeBlockInfo *block, u32 maxCycles)
{
    Front state{};
    state.ops = scratch;
    state.start = block->vaddr;
    state.maxCycles = maxCycles;
    state.fetch = fetchWord;
    state.mode = block->fpu_cfg.full;
    state.mmu = mmu_enabled();
    state.descriptors = OpDesc;
    state.floatHack = config::DynarecFloatHack ? 1 : 0;
    state.disabled = sr.FD;
    state.physical = block->addr;
    state.skipIdle = config::DynarecIdleSkip ? 1 : 0;
    state.clockScale = config::DynarecDownclock;
    state.useDivMatcher = config::DynarecSafeMode ? 0u : 1u;
    const u32 status = asm01_decode(&state);
    if (state.failure)
        std::rethrow_exception(state.failure);
    // No SHIL or metadata has been committed yet. Re-decode this block
    // using the GUI06 recognizer for DIV0U/S + 32 ROTCL / DIV1 pairs.
    if (status == 4)
        return dec_DecodeBlockGUI06(block, maxCycles);
    if (status == 2) {
        Do_Exception(next_pc, 0x800, 0x100);
        return false;
    }
    if (status == 3)
        throw FlycastException("ASM02 branch in delay slot");
    if (status || state.count > 511 || !state.codeSize)
        throw FlycastException("ASM02 failed to decode SH4 block");
    block->oplist.assign(scratch, scratch + state.count);
    block->sh4_code_size = state.codeSize;
    block->guest_opcodes = state.guestCount;
    block->NextBlock = state.next;
    block->BranchBlock = state.branch;
    block->BlockType = static_cast<BlockEndType>(state.endType);
    block->has_fpu_op = state.hasFpu != 0;
    block->has_jcond = state.hasJcond != 0;
    if (state.skipIdle && !state.mmu)
        state.knownIdle = std::strstr(idleHashes, block->hash()) != nullptr;
    block->guest_cycles = asm01_cost(&state);
    return true;
}
