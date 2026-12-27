/*
    Created on: Jun 5, 2019

	Copyright 2019 flyinghead

	This file is part of reicast.

    reicast is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 2 of the License, or
    (at your option) any later version.

    reicast is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with reicast.  If not, see <https://www.gnu.org/licenses/>.
 */
#pragma once
#include <map>
#include <deque>
#include "types.h"
#include "decoder.h"
#include "hw/sh4/modules/mmu.h"
#include "ssa.h"

#define ssa_printf(...) DEBUG_LOG(DYNAREC, __VA_ARGS__)

template<typename nreg_t, typename nregf_t>
class GxmRegAlloc03
{
public:
	GxmRegAlloc03() = default;
	virtual ~GxmRegAlloc03() = default;

	void DoAlloc(RuntimeBlockInfo* block, const nreg_t* regs_avail, const nregf_t* regsf_avail)
	{
		this->block = block;
		SSAOptimizer optim(block);
		optim.AddVersionPass();
		reg01Ready = false;

		verify(host_gregs.empty());
		while (*regs_avail != (nreg_t)-1)
			host_gregs.push_back(*regs_avail++);

		verify(host_fregs.empty());
		while (*regsf_avail != (nregf_t)-1)
			host_fregs.push_back(*regsf_avail++);
	}

	void OpBegin(shil_opcode* op, int opid)
	{
		opnum = opid;
		if (op->op == shop_ifb)
		{
			FlushAllRegs(true);
		}
		else if (mmu_enabled() && (op->op == shop_readm || op->op == shop_writem || op->op == shop_pref))
		{
			FlushAllRegs(false);
		}
		else if (op->op == shop_sync_sr)
		{
			//FlushReg(reg_sr_T, true);
			FlushReg(reg_sr_status, true);
			FlushReg(reg_old_sr_status, true);
			for (int i = reg_r0; i <= reg_r7; i++)
				FlushReg((Sh4RegType)i, true);
			for (int i = reg_r0_Bank; i <= reg_r7_Bank; i++)
				FlushReg((Sh4RegType)i, true);
		}
		else if (op->op == shop_sync_fpscr)
		{
			FlushReg(reg_fpscr, true);
			FlushReg(reg_old_fpscr, true);
			for (int i = reg_fr_0; i <= reg_xf_15; i++)
				FlushReg((Sh4RegType)i, true);
		}
		// Flush regs used by vector ops
		if (op->rs1.is_reg() && op->rs1.count() > 1)
		{
			for (u32 i = 0; i < op->rs1.count(); i++)
				FlushReg((Sh4RegType)(op->rs1._reg + i), false);
		}
		if (op->rs2.is_reg() && op->rs2.count() > 1)
		{
			for (u32 i = 0; i < op->rs2.count(); i++)
				FlushReg((Sh4RegType)(op->rs2._reg + i), false);
		}
		if (op->rs3.is_reg() && op->rs3.count() > 1)
		{
			for (u32 i = 0; i < op->rs3.count(); i++)
				FlushReg((Sh4RegType)(op->rs3._reg + i), false);
		}
		if (op->op != shop_ifb)
		{
            // SH4-MEM01: under GPR pressure, reuse an overwritten host
            // destination for one last-use input. The ARM operations below
            // allow Rd == Rn or Rd == Rm. No guest memory op is removed.
            if (host_gregs.empty() && op->rd.is_r32i() && !op->delay_slot &&
                op->rd2.is_null() && op->rs3.is_null() && pending_flushes.empty() &&
                !fast_forwarding && !mmu_enabled())
            {
                const auto gpr = [](const shil_param& p) {
                    return p.is_r32i() && p._reg >= reg_r0 && p._reg <= reg_r15;
                };
                const bool binary = op->op == shop_add || op->op == shop_sub ||
                    op->op == shop_and || op->op == shop_or || op->op == shop_xor;
                if (gpr(op->rd) && gpr(op->rs1) && op->rd._reg != op->rs1._reg &&
                    ((op->op == shop_mov32 && op->rs2.is_null()) ||
                     (binary && (op->rs2.is_imm() ||
                        (gpr(op->rs2) && op->rs2._reg != op->rd._reg)))))
                {
                    const auto dst = reg_alloced.find(op->rd._reg);
                    if (dst != reg_alloced.end() && !dst->second.write_back &&
                        u32(dst->second.version) + 1u == u32(op->rd.version[0]))
                    {
                        auto borrow = [&](const shil_param& p) {
                            if (reg_alloced.count(p._reg) ||
                                NextScalarUse01(p._reg, p.version[0], u32(opnum)+1u) != -1)
                                return false;
                            const u32 host = dst->second.host_reg;
                            // The missing source is loaded from its original
                            // context slot. Keep both names until OpEnd.
                            reg_alloced[p._reg] = {host,p.version[0],false,false};
                            pending_flushes.push_back(p._reg);
                            Preload(p._reg, (nreg_t)host);
                            return true;
                        };
                        if (!borrow(op->rs1) && gpr(op->rs2) && op->rs2._reg != op->rs1._reg)
                            borrow(op->rs2);
                    }
                }
            }
			AllocSourceReg(op->rs1);
			AllocSourceReg(op->rs2);
			AllocSourceReg(op->rs3);
			// Hard flush vector ops destination regs
			// Note that this is incorrect if a reg is both src (scalar) and dest (vec). However such an op doesn't exist.
			if (op->rd.is_reg() && op->rd.count() > 1)
			{
				for (u32 i = 0; i < op->rd.count(); i++)
				{
					verify(reg_alloced.count((Sh4RegType)(op->rd._reg + i)) == 0 || !reg_alloced[(Sh4RegType)(op->rd._reg + i)].write_back);
					FlushReg((Sh4RegType)(op->rd._reg + i), true);
				}
			}
			if (op->rd2.is_reg() && op->rd2.count() > 1)
			{
				for (u32 i = 0; i < op->rd2.count(); i++)
				{
					verify(reg_alloced.count((Sh4RegType)(op->rd2._reg + i)) == 0 || !reg_alloced[(Sh4RegType)(op->rd2._reg + i)].write_back);
					FlushReg((Sh4RegType)(op->rd2._reg + i), true);
				}
			}
			
#ifdef GXM_SH4_OPT03_ALLOC
            // Take a clean, dying integer copy source. Both names must remain
            // mapped until OpEnd, exactly like an ordinary destination spill.
            if (!mmu_enabled() && op->op==shop_mov32 && !op->delay_slot &&
                op->rd.is_r32i() && op->rs1.is_r32i() && op->rd2.is_null() &&
                op->rs2.is_null() && op->rs3.is_null() &&
                op->rd._reg>=reg_r0 && op->rd._reg<=reg_r15 &&
                op->rs1._reg>=reg_r0 && op->rs1._reg<=reg_r15 &&
                !reg_alloced.count(op->rd._reg) && pending_flushes.empty()) {
                const auto src=reg_alloced.find(op->rs1._reg);
                if (src!=reg_alloced.end() && !src->second.dirty && !src->second.write_back &&
                    src->second.version==op->rs1.version[0]) {
                    bool live=false;
                    for (size_t j=size_t(opnum)+1;j<block->oplist.size();++j) {
                        auto* next=&block->oplist[j];
                        if (UsesReg(next,src->first,src->second.version,false) ||
                            UsesReg(next,src->first,src->second.version,true)) {
                            live=true;
                            break;
                        }
                        if (DefsReg(next,src->first,false) || DefsReg(next,src->first,true)) break;
                    }
                    if (!live) {
                        pending_flushes.push_back(src->first);
                        host_gregs.push_back((nreg_t)src->second.host_reg);
                    }
                }
            }
#endif
            // SH4-REG04: coalesce scalar VFP moves. A dirty source needs a
            // proven overwrite, since memory may still hold an older value.
            // Keep both mappings until OpEnd, as for destination spills.
            if (op->op == shop_mov32 && op->rd.is_r32f() && op->rs1.is_r32f()
                && !op->delay_slot && !fast_forwarding && !mmu_enabled()
                && op->rd2.is_null() && op->rs2.is_null() && op->rs3.is_null()
                && IsFloat(op->rd._reg) && IsFloat(op->rs1._reg)
                && (op->rd._reg < reg_xf_0) == (op->rs1._reg < reg_xf_0)
                && pending_flushes.empty() && op->rd._reg != op->rs1._reg)
            {
                const auto src02 = reg_alloced.find(op->rs1._reg);
                if (src02 != reg_alloced.end()
                    && !src02->second.write_back && src02->second.version == op->rs1.version[0])
                {
                    // A partial lookahead cannot prove last use. Bail out if
                    // the end of the block or a scalar redefinition isn't seen.
                    const bool dirty04 = src02->second.dirty;
                    size_t j = size_t(opnum) + 1;
                    bool safe02 = false;
                    for (; j < block->oplist.size() && j <= size_t(opnum) + 32; ++j)
                    {
                        auto* n = &block->oplist[j];
                        // Never extend the new case across a memory access
                        // or delay slot. Leave REG03's clean path unchanged.
                        if (dirty04 && (n->delay_slot || n->op == shop_readm ||
                            n->op == shop_writem || n->op == shop_pref))
                            break;
                        if (n->op == shop_ifb || n->op == shop_sync_fpscr ||
                            n->op == shop_frswap || n->op == shop_sync_sr ||
                            UsesReg(n, src02->first, src02->second.version, false) ||
                            UsesReg(n, src02->first, src02->second.version, true) ||
                            DefsReg(n, src02->first, true))
                            break;
                        if (DefsReg(n, src02->first, false))
                        {
                            // Read checks above must precede this test for
                            // read-modify-write and overlapping operands.
                            safe02 = !dirty04 || (n->rd.is_r32f() &&
                                n->rd._reg == src02->first && n->rd2.is_null() &&
                                u32(n->rd.version[0]) == u32(src02->second.version) + 1u);
                            break;
                        }
                    }
                    if (safe02 || (!dirty04 && j == block->oplist.size()))
                    {
                        // SH4-REG03: the scalar write fully replaces the old
                        // destination. Only release its lane if no store is due.
                        const auto dest03 = reg_alloced.find(op->rd._reg);
                        const bool mapped03 = dest03 != reg_alloced.end();
                        if (!mapped03 || (!dest03->second.write_back
                            && dest03->second.host_reg != src02->second.host_reg
                            && u32(dest03->second.version) + 1u == u32(op->rd.version[0])))
                        {
                            if (mapped03)
                                FlushReg(op->rd._reg, true);
                            pending_flushes.push_back(src02->first);
                            host_fregs.push_back((nregf_t)src02->second.host_reg);
                        }
                    }
                }
            }
            AllocDestReg(op->rd);
			AllocDestReg(op->rd2);
		}
		ssa_printf("%08x  %s gregs %zd fregs %zd", block->vaddr + op->guest_offs, op->dissasm().c_str(), host_gregs.size(), host_fregs.size());
	}

	void OpEnd(shil_opcode* op)
	{
		for (Sh4RegType reg : pending_flushes)
		{
			verify(!reg_alloced[reg].write_back);
			reg_alloced.erase(reg);
		}
		pending_flushes.clear();

		// Flush normally
		for (auto const& reg : reg_alloced)
		{
			FlushReg(reg.first, false);
		}

		// Hard flush all dirty regs. Useful for troubleshooting
//		while (!reg_alloced.empty())
//		{
//			auto it = reg_alloced.begin();
//
//			if (it->second.dirty)
//				it->second.write_back = true;
//			FlushReg(it->first, true);
//		}

		// Final writebacks
		if (op >= &block->oplist.back())
		{
			FlushAllRegs(false);
			final_opend = true;
		}
	}

    // PERF36: mirror a dynamic F64 transfer in a free D register.
    // A zero return selects the original D0 path. No spills during pair allocation.
    int ArmPair36(const shil_param& p, bool load)
    {
        if (!p.is_r64f() || mmu_enabled() || fast_forwarding || !pending_flushes.empty())
            return 0;
        const Sh4RegType lo = p._reg;
        if (lo < reg_fr_0 || lo >= reg_xf_15 || ((lo - reg_fr_0) & 1))
            return 0;
        const Sh4RegType hi = (Sh4RegType)(lo + 1);
        if (shil_param(hi).reg_nofs() != p.reg_nofs() + 4)
            return 0;
        auto a = reg_alloced.find(lo);
        auto b = reg_alloced.find(hi);
        if (!load)
        {
            if (a == reg_alloced.end() || b == reg_alloced.end()
                || a->second.version != p.version[0] || b->second.version != p.version[1]
                || a->second.dirty || b->second.dirty)
                return 0;
            const u32 first = a->second.host_reg;
            return first >= 16 && first <= 30 && !(first & 1)
                && b->second.host_reg == first + 1 ? int(first / 2) : 0;
        }
        if (a != reg_alloced.end() || b != reg_alloced.end() || host_fregs.size() < 4)
            return 0;
        bool useful = false;
        for (size_t i = opnum + 1; i < block->oplist.size() && i <= size_t(opnum) + 12; ++i)
        {
            shil_opcode* next = &block->oplist[i];
            if (next->op == shop_ifb || next->op == shop_sync_fpscr || next->op == shop_frswap)
                break;
            if (UsesReg(next,lo,p.version[0],false) || UsesReg(next,hi,p.version[1],false)
                || (next->op == shop_writem && next->rs2.is_r64f()
                    && next->rs2._reg == lo && !next->rs1.is_imm()))
            {
                useful = true;
                break;
            }
            if (DefsReg(next,lo,false) || DefsReg(next,hi,false)
                || DefsReg(next,lo,true) || DefsReg(next,hi,true))
                break;
        }
        if (!useful)
            return 0;
        unsigned mask = 0;
        for (auto f : host_fregs)
            if (unsigned(f) >= 16 && unsigned(f) <= 31)
                mask |= 1u << unsigned(f);
        for (int first = 30; first >= 16; first -= 2)
        {
            if (((mask >> first) & 3u) != 3u)
                continue;
            for (auto it = host_fregs.begin(); it != host_fregs.end(); )
                if (*it == first || *it == first + 1)
                    it = host_fregs.erase(it);
                else
                    ++it;
            // PERF37: mirror unless both lanes are proven dead after register forwarding.
            reg_alloced[lo] = { unsigned(first), p.version[0], false, false };
            reg_alloced[hi] = { unsigned(first+1), p.version[1], false, false };
            return first / 2;
        }
        return 0;
    }

    // ARM32 only. Called after a successful ArmPair36 load under nvmem.
    // Between the load and full redefinition, allow only integer address
    // operations and dynamic pair transfers. None can spill an FPU register:
    // pair loads take free slots only, pair stores have no destination.
    bool OmitMirror37(const shil_param& p)
    {
        if (mmu_enabled() || fast_forwarding || !ArmPair36(p, false))
            return false;
        auto integer = [](const shil_param& x) {
            return x.is_null() || x.is_imm() || x.is_r32i();
        };
        bool forwarded = false;
        for (size_t i = size_t(opnum)+1; i < block->oplist.size() && i <= size_t(opnum)+32; ++i)
        {
            const auto& n = block->oplist[i];
            if (n.op != shop_add && n.op != shop_sub && n.op != shop_mov32
                && n.op != shop_readm && n.op != shop_writem)
                return false;
            if (n.delay_slot || !n.rd2.is_null() || !integer(n.rs3))
                return false;
            if (n.op == shop_add || n.op == shop_sub || n.op == shop_mov32)
            {
                if (!n.rd.is_r32i() || !integer(n.rs1) || !integer(n.rs2))
                    return false;
                continue;
            }
            if ((n.op != shop_readm && n.op != shop_writem)
                || (n.flags & 0x7f) != 8 || !n.rs1.is_r32i())
                return false;
            const bool write = n.op == shop_writem;
            if (!(write ? n.rd : n.rs2).is_null())
                return false;
            const auto& pair = write ? n.rs2 : n.rd;
            if (!pair.is_r64f() || pair._reg < reg_fr_0 || pair._reg >= reg_xf_15
                || ((pair._reg - reg_fr_0) & 1))
                return false;
            if (pair._reg != p._reg)
                continue;
            if (!write)
                return forwarded && pair.version[0] == p.version[0]+1
                                 && pair.version[1] == p.version[1]+1;
            if (pair.version[0] != p.version[0] || pair.version[1] != p.version[1])
                return false;
            forwarded = true;
        }
        return false;
    }

    void SetOpnum(int num)
	{
		fast_forwarding = true;
		for (int i = 0; i < num; i++)
		{
			shil_opcode* op = &block->oplist[i];
			OpBegin(op, i);
			OpEnd(op);
		}
		OpBegin(&block->oplist[num], num);
		fast_forwarding = false;
	}

	bool IsAllocAny(const shil_param& prm)
	{
		if (prm.is_reg())
		{
			bool rv = IsAllocAny(prm._reg);
			if (prm.count() != 1)
			{
				for (u32 i = 1;i < prm.count(); i++)
					verify(IsAllocAny((Sh4RegType)(prm._reg + i)) == rv);
			}
			return rv;
		}
		else
		{
			return false;
		}
	}

	bool IsAllocg(const shil_param& prm)
	{
		if (prm.is_reg())
		{
			verify(prm.count() == 1);
			return IsAllocg(prm._reg);
		}
		else
		{
			return false;
		}
	}

	bool IsAllocf(const shil_param& prm)
	{
		if (prm.is_reg())
		{
			verify(prm.count() == 1);
			return IsAllocf(prm._reg);
		}
		else
		{
			return false;
		}
	}

	nreg_t mapg(const shil_param& prm)
	{
		verify(IsAllocg(prm));
		verify(prm.count() == 1);
		return mapg(prm._reg);
	}

	nregf_t mapf(const shil_param& prm)
	{
		verify(IsAllocf(prm));
		verify(prm.count() == 1);
		return mapf(prm._reg);
	}

	bool reg_used(nreg_t host_reg)
	{
		for (auto const& reg : reg_alloced)
			if ((nreg_t)reg.second.host_reg == host_reg && !IsFloat(reg.first))
				return true;
		return false;
	}

	bool regf_used(nregf_t host_reg)
	{
		for (auto const& reg : reg_alloced)
			if ((nregf_t)reg.second.host_reg == host_reg && IsFloat(reg.first))
				return true;
		return false;
	}

	void Cleanup() {
		verify(final_opend || block->oplist.empty());
		final_opend = false;
		FlushAllRegs(true);
		verify(reg_alloced.empty());
		verify(pending_flushes.empty());
		reg01Ready = false;
		block = NULL;
		host_fregs.clear();
		host_gregs.clear();
	}

	virtual void Preload(u32 reg, nreg_t nreg) = 0;
	virtual void Writeback(u32 reg, nreg_t nreg) = 0;

	virtual void Preload_FPU(u32 reg, nregf_t nreg) = 0;
	virtual void Writeback_FPU(u32 reg, nregf_t nreg) = 0;

private:
	struct reg_alloc {
		u32 host_reg;
		u16 version;
		bool write_back;
		bool dirty;
	};

	bool IsFloat(Sh4RegType reg)
	{
		return reg >= reg_fr_0 && reg <= reg_xf_15;
	}

	nreg_t mapg(Sh4RegType reg)
	{
		verify(reg_alloced.count(reg));
		return (nreg_t)reg_alloced[reg].host_reg;
	}

	nregf_t mapf(Sh4RegType reg)
	{
		verify(reg_alloced.count(reg));
		return (nregf_t)reg_alloced[reg].host_reg;
	}

	bool IsAllocf(Sh4RegType reg)
	{
		if (!IsFloat(reg))
			return false;
		return reg_alloced.find(reg) != reg_alloced.end();
	}

	bool IsAllocg(Sh4RegType reg)
	{
		if (IsFloat(reg))
			return false;
		return reg_alloced.find(reg) != reg_alloced.end();
	}

	bool IsAllocAny(Sh4RegType reg)
	{
		return IsAllocg(reg) || IsAllocf(reg);
	}

	void WriteBackReg(Sh4RegType reg_num, struct reg_alloc& reg_alloc)
	{
		if (reg_alloc.write_back)
		{
			if (!fast_forwarding)
			{
				ssa_printf("WB %s.%d <- %cx", name_reg(reg_num).c_str(), reg_alloc.version, 'a' + reg_alloc.host_reg);
				if (IsFloat(reg_num))
					Writeback_FPU(reg_num, (nregf_t)reg_alloc.host_reg);
				else
					Writeback(reg_num, (nreg_t)reg_alloc.host_reg);
			}
			reg_alloc.write_back = false;
			reg_alloc.dirty = false;
		}
	}

	void FlushReg(Sh4RegType reg_num, bool hard)
	{
		auto reg = reg_alloced.find(reg_num);
		if (reg != reg_alloced.end())
		{
			WriteBackReg(reg->first, reg->second);
			if (hard)
			{
				u32 host_reg = reg->second.host_reg;
				reg_alloced.erase(reg);
				if (IsFloat(reg_num))
					host_fregs.push_front((nregf_t)host_reg);
				else
					host_gregs.push_front((nreg_t)host_reg);
			}
		}
	}

	void FlushAllRegs(bool hard)
	{
		if (hard)
		{
			while (!reg_alloced.empty())
				FlushReg(reg_alloced.begin()->first, true);
		}
		else
		{
			for (auto const& reg : reg_alloced)
				FlushReg(reg.first, false);
		}
	}

	void AllocSourceReg(const shil_param& param)
	{
		if (param.is_reg() && param.count() == 1)	// TODO EXPLODE_SPANS?
		{
			auto it = reg_alloced.find(param._reg);
			if (it == reg_alloced.end())
			{
				u32 host_reg;
				if (param.is_r32i())
				{
					if (host_gregs.empty())
					{
						SpillReg(false, true);
						verify(!host_gregs.empty());
					}
					host_reg = host_gregs.back();
					host_gregs.pop_back();
				}
				else
				{
					if (host_fregs.empty())
					{
						SpillReg(true, true);
						verify(!host_fregs.empty());
					}
					host_reg = host_fregs.back();
					host_fregs.pop_back();
				}
				reg_alloced[param._reg] = { host_reg, param.version[0], false, false };
				if (!fast_forwarding)
				{
					ssa_printf("PL %s.%d -> %cx", name_reg(param._reg).c_str(), param.version[0], 'a' + host_reg);
					if (IsFloat(param._reg))
						Preload_FPU(param._reg, (nregf_t)host_reg);
					else
						Preload(param._reg, (nreg_t)host_reg);
				}
			}
		}
	}

	bool NeedsWriteBack(Sh4RegType reg, u32 version)
	{
		for (size_t i = opnum + 1; i < block->oplist.size(); i++)
		{
			shil_opcode* op = &block->oplist[i];
			// if a subsequent op needs all or some regs flushed to mem
			// TODO we could look at the ifb op to optimize what to flush
			if (op->op == shop_ifb || (mmu_enabled() && (op->op == shop_readm || op->op == shop_writem || op->op == shop_pref)))
				return true;
			if (op->op == shop_sync_sr && (/*reg == reg_sr_T ||*/ reg == reg_sr_status || reg == reg_old_sr_status || (reg >= reg_r0 && reg <= reg_r7)
					|| (reg >= reg_r0_Bank && reg <= reg_r7_Bank)))
				return true;
			if (op->op == shop_sync_fpscr && (reg == reg_fpscr || reg == reg_old_fpscr || (reg >= reg_fr_0 && reg <= reg_xf_15)))
				return true;
			// if reg is used by a subsequent vector op that doesn't use reg allocation
			if (UsesReg(op, reg, version, true))
				return true;
			// no writeback needed if redefined
			if (DefsReg(op, reg, true))
				return false;
			if (DefsReg(op, reg, false))
				return false;
		}

		return true;
	}

	void AllocDestReg(const shil_param& param)
	{
		if (param.is_reg() && param.count() == 1)	// TODO EXPLODE_SPANS?
		{
			auto it = reg_alloced.find(param._reg);
			if (it == reg_alloced.end())
			{
				u32 host_reg;
				if (param.is_r32i())
				{
					if (host_gregs.empty())
					{
						SpillReg(false, false);
						verify(!host_gregs.empty());
					}
					host_reg = host_gregs.back();
					host_gregs.pop_back();
				}
				else
				{
					if (host_fregs.empty())
					{
						SpillReg(true, false);
						verify(!host_fregs.empty());
					}
					host_reg = host_fregs.back();
					host_fregs.pop_back();
				}
				reg_alloced[param._reg] = { host_reg, param.version[0], NeedsWriteBack(param._reg, param.version[0]), true };
				ssa_printf("   %s.%d -> %cx %s", name_reg(param._reg).c_str(), param.version[0], 'a' + host_reg, reg_alloced[param._reg].write_back ? "(wb)" : "");
			}
			else
			{
				reg_alloc& reg = reg_alloced[param._reg];
				verify(!reg.write_back);
				reg.write_back = NeedsWriteBack(param._reg, param.version[0]);
				reg.dirty = true;
				reg.version = param.version[0];
			}
			verify(reg_alloced[param._reg].dirty);
		}
	}

    // SH4-REG01: transient bitmap in the allocator, not in cached guest blocks.
    // Only the spill search uses this. Writeback, copy and vector rules still
    // use their own scans. No heap allocation and no persistent per-block data.
    static_assert(int(reg_r15) - int(reg_r0) == 15, "non-contiguous SH4 GPRs");
    u32 reg01Reads[16][16];
    bool reg01Ready = false;

    void MarkRead01(const shil_param& p, u32 pos)
    {
        if (!p.is_reg() || p.count() != 1)
            return;
        const u32 slot = u32(p._reg) - u32(reg_r0);
        if (slot < 16)
            reg01Reads[slot][pos >> 5] |= u32(1) << (pos & 31);
    }

    int NextScalarUse01(Sh4RegType name, u16 version, u32 first)
    {
        const u32 count = u32(block->oplist.size());
        if (first >= count)
            return -1;
        const u32 slot = u32(name) - u32(reg_r0);
        if (slot >= 16 || count > 512 || fast_forwarding ||
            (!reg01Ready && count - first < 16))
        {
            // Original path, including special registers and the FPU.
            for (u32 i = first; i < count; ++i)
                if (UsesReg(&block->oplist[i], name, version, false))
                    return int(i);
            return -1;
        }
        if (!reg01Ready)
        {
            memset(reg01Reads, 0, sizeof(reg01Reads));
            for (u32 i = 0; i < count; ++i)
            {
                const auto& op = block->oplist[i];
                MarkRead01(op.rs1, i);
                MarkRead01(op.rs2, i);
                MarkRead01(op.rs3, i);
            }
            reg01Ready = true;
        }
        // Read-only index. Lookup is independent of query order. Check the
        // exact SSA version even when the same register is redefined later.
        u32 mask = ~u32(0) << (first & 31);
        for (u32 word = first >> 5; word <= ((count - 1) >> 5); ++word)
        {
            u32 hits = reg01Reads[slot][word] & mask;
            while (hits)
            {
                const u32 i = word * 32 + u32(__builtin_ctz(hits));
                if (UsesReg(&block->oplist[i], name, version, false))
                    return int(i);
                hits &= hits - 1;
            }
            mask = ~u32(0);
        }
        return -1;
    }

	void SpillReg(bool freg, bool source)
	{
		Sh4RegType spilled_reg = Sh4RegType::NoReg;
		int latest_use = -1;
#ifdef GXM_SH4_OPT03_KEEP
        int best03=-5;
#endif

		for (auto const& reg : reg_alloced)
		{
			if (IsFloat(reg.first) != freg)
				continue;
			// Don't spill already spilled regs
			bool pending = false;
			for (auto& pending_reg : pending_flushes)
				if (pending_reg == reg.first)
				{
					pending = true;
					break;
				}
			if (pending)
				continue;

			// Don't spill current op scalar dest regs
			shil_opcode* op = &block->oplist[opnum];
			if (DefsReg(op, reg.first, false))
				continue;

			// Include the current op for a source, skip it for a destination.
			const int first_use = NextScalarUse01(reg.first, reg.second.version,
			                                      u32(opnum) + (source ? 0u : 1u));
			if (first_use == -1)
			{
				latest_use = -1;
				spilled_reg = reg.first;
				break;
			}
			
#ifdef GXM_SH4_OPT03_KEEP
            // Protect live dirty integer temporaries when bringing in sources.
            // A dead candidate still wins. Never change the eligibility rules.
            if (source && !freg && !mmu_enabled() && first_use>opnum) {
                const int penalty03=(reg.second.dirty && !reg.second.write_back) ? 4 : 0;
                const int score03=first_use-opnum-penalty03;
                if (latest_use==-1 || score03>best03) {
                    latest_use=first_use;
                    best03=score03;
                    spilled_reg=reg.first;
                }
                continue;
            }
#endif
            if (first_use > latest_use && first_use > opnum)
			{
				latest_use = first_use;
				spilled_reg = reg.first;
			}
		}
		if (latest_use != -1)
		{
			ssa_printf("GxmRegAlloc03: non optimal alloc? reg %s used in op %d", name_reg(spilled_reg).c_str(), latest_use);
			spills++;
			// need to write-back if dirty so reload works
			if (reg_alloced[spilled_reg].dirty)
				reg_alloced[spilled_reg].write_back = true;
		}
		verify(spilled_reg != Sh4RegType::NoReg);

		if (source)
			FlushReg(spilled_reg, true);
		else
		{
			// Delay the eviction of spilled regs from the map due to dest register allocation.
			// It's possible that the same host reg is allocated to a source operand
			// and to the (future) dest operand. In this case we want to keep both mappings
			// until the current op is done.
			WriteBackReg(spilled_reg, reg_alloced[spilled_reg]);
			u32 host_reg = reg_alloced[spilled_reg].host_reg;
			if (IsFloat(spilled_reg))
				host_fregs.push_front((nregf_t)host_reg);
			else
				host_gregs.push_front((nreg_t)host_reg);
			pending_flushes.push_back(spilled_reg);
		}
	}

	bool IsVectorOp(shil_opcode* op)
	{
		return op->rs1.count() > 1 || op->rs2.count() > 1 || op->rs3.count() > 1 || op->rd.count() > 1 || op->rd2.count() > 1;
	}

	bool UsesReg(shil_opcode* op, Sh4RegType reg, u32 version, bool vector)
	{
		if (op->rs1.is_reg() && reg >= op->rs1._reg && reg < (Sh4RegType)(op->rs1._reg + op->rs1.count())
				&& version == op->rs1.version[reg - op->rs1._reg]
				&& vector == (op->rs1.count() > 1))
			return true;
		if (op->rs2.is_reg() && reg >= op->rs2._reg && reg < (Sh4RegType)(op->rs2._reg + op->rs2.count())
				&& version == op->rs2.version[reg - op->rs2._reg]
				&& vector == (op->rs2.count() > 1))
			return true;
		if (op->rs3.is_reg() && reg >= op->rs3._reg && reg < (Sh4RegType)(op->rs3._reg + op->rs3.count())
				&& version == op->rs3.version[reg - op->rs3._reg]
				&& vector == (op->rs3.count() > 1))
			return true;

		return false;
	}

	bool DefsReg(shil_opcode* op, Sh4RegType reg, bool vector)
	{
		if (op->rd.is_reg() && reg >= op->rd._reg && reg < (Sh4RegType)(op->rd._reg + op->rd.count())
				&& vector == (op->rd.count() > 1))
			return true;
		if (op->rd2.is_reg() && reg >= op->rd2._reg && reg < (Sh4RegType)(op->rd2._reg + op->rd2.count())
				&& vector == (op->rd2.count() > 1))
			return true;
		return false;
	}
#if 0
	// Currently unused. Doesn't seem to help much
	bool DefsReg(int from, int to, Sh4RegType reg)
	{
		for (int i = from; i <= to; i++)
		{
			shil_opcode* op = &block->oplist[i];
			if (op->rd.is_reg() && reg >= op->rd._reg && reg < (Sh4RegType)(op->rd._reg + op->rd.count()))
				return true;
			if (op->rd2.is_reg() && reg >= op->rd2._reg && reg < (Sh4RegType)(op->rd2._reg + op->rd2.count()))
				return true;
		}
		return false;
	}

	bool EarlyLoad(int cur_op, int early_op)
	{
		shil_opcode* op = &block->oplist[cur_op];
		shil_opcode* next_op = &block->oplist[early_op];
		if (next_op->op == shop_ifb || next_op->op == shop_sync_sr || next_op->op == shop_sync_fpscr)
			return false;
		if (next_op->rs1.is_r32() && !DefsReg(cur_op, early_op - 1, next_op->rs1._reg))
		{
			if ((next_op->rs1.is_r32i() && !host_gregs.empty())
					|| (next_op->rs1.is_r32f() && !host_fregs.empty()))
			{
				ssa_printf("Early loading (+%d) rs1: %s", early_op - cur_op, name_reg(next_op->rs1._reg).c_str());
				AllocSourceReg(next_op->rs1);
			}
		}
		if (next_op->rs2.is_r32() && !DefsReg(cur_op, early_op - 1, next_op->rs2._reg))
		{
			if ((next_op->rs2.is_r32i() && !host_gregs.empty())
					|| (next_op->rs2.is_r32f() && !host_fregs.empty()))
			{
				ssa_printf("Early loading (+%d) rs2: %s", early_op - cur_op, name_reg(next_op->rs1._reg).c_str());
				AllocSourceReg(next_op->rs2);
			}
		}
		if (next_op->rs3.is_r32() && !DefsReg(cur_op, early_op - 1, next_op->rs3._reg))
		{
			if ((next_op->rs3.is_r32i() && !host_gregs.empty())
					|| (next_op->rs3.is_r32f() && !host_fregs.empty()))
			{
				ssa_printf("Early loading (+%d) rs3: %s", early_op - cur_op, name_reg(next_op->rs1._reg).c_str());
				AllocSourceReg(next_op->rs3);
			}
		}
		return true;
	}
#endif

	RuntimeBlockInfo* block = NULL;
	std::deque<nreg_t> host_gregs;
	std::deque<nregf_t> host_fregs;
	std::vector<Sh4RegType> pending_flushes;
	std::map<Sh4RegType, reg_alloc> reg_alloced;
	int opnum = 0;

	bool final_opend = false;
	bool fast_forwarding = false;
public:
	u32 spills = 0;
};
