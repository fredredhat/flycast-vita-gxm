#if defined(__vita__)
#include <psp2/kernel/processmgr.h>
#endif
#include <stdio.h>
#include <cstdio>
/*
	Highly inefficient and boring interpreter. Nothing special here
*/

#include "types.h"

#include "../sh4_interpreter.h"
#include "../sh4_opcode_list.h"
#include "../sh4_core.h"
#include "../sh4_interrupts.h"
#include "hw/sh4/sh4_mem.h"
#include "../sh4_sched.h"
#include "hw/holly/sb.h"
#include "../sh4_cache.h"
#include "debug/gdb_server.h"

#define CPU_RATIO      (8)

sh4_icache icache;
sh4_ocache ocache;

static void ExecuteOpcode(u16 op)
{
	if (sr.FD == 1 && OpDesc[op]->IsFloatingPoint())
		RaiseFPUDisableException();
	OpPtr[op](op);
	p_sh4rcb->cntx.cycle_counter -= CPU_RATIO;
}

static u16 ReadNexOp()
{
	u32 addr = next_pc;
	next_pc += 2;

	// VITA_FETCH_COMPARE_V1
	u16 value = IReadMem16(addr);

#ifdef __vita__
	static unsigned vitaFetchProbeCount = 0;

	if (vitaFetchProbeCount < 2 &&
	    (addr == 0xAC008300 || addr == 0xAC008302))
	{
		++vitaFetchProbeCount;

		const u8 *p = GetMemPtr(addr, 2);

		unsigned ramValue = p != nullptr
			? (unsigned)p[0] | ((unsigned)p[1] << 8)
			: 0xFFFFu;

		unsigned noMmuAC = ReadMem16_nommu(addr);
		unsigned noMmu8C = ReadMem16_nommu(
			0x8C000000u | (addr & 0x1FFFFFFFu));

		FILE *f = std::fopen(
			"ux0:data/flycast-v11-fetch.log", "a");

		if (f != nullptr)
		{
			std::fprintf(f,
				"FETCH PC=%08X NORMAL=%04X RAM=%04X "
				"NOMMU_AC=%04X NOMMU_8C=%04X PTR=%d\\n",
				(unsigned)addr,
				(unsigned)value,
				ramValue,
				noMmuAC,
				noMmu8C,
				p != nullptr ? 1 : 0);
			std::fclose(f);
		}
	}
#endif

	return value;
}

#ifdef __vita__
static void vita_sh4_interpreter_trace(const char *message)
{
    FILE *f = std::fopen("ux0:data/flycast-v11-sh4.log", "a");
    if (f != nullptr) {
        std::fputs(message, f);
        std::fputc(10, f);
        std::fclose(f);
    }
}
#endif

// FLYCAST_SH4_TRACE_V1 : diagnostic PS Vita
#if 0 // V4_PERFORMANCE_DISABLE_FLYCAST_SH4_TRACE_V1
static void flycast_sh4_trace(
    const char* phase,
    unsigned long long n,
    u32 pc)
{
    FILE* f = fopen(
        "ux0:data/flycast-sh4-diag.log", "a");
    if (!f)
        return;

    fprintf(f,
        "SH4TRACE %-18s n=%llu PC=%08X PEND=%08X SCHED=%d CYCLES=%d\n",
        phase, n, (unsigned int)pc,
        (unsigned int)Sh4cntx.interrupt_pend,
        (int)Sh4cntx.sh4_sched_next,
        (int)p_sh4rcb->cntx.cycle_counter);
    fclose(f);
}
#endif

#if defined(__vita__)
#define flycast_sh4_trace(...) ((void)0)
#endif

static void Sh4_int_Run()
{
	sh4_int_bCpuRun = true;
#if defined(__vita__)
    static unsigned long long flycast_diag_ops = 0;
    static unsigned int flycast_diag_starts = 0;
    if (flycast_diag_starts++ < 4)
        flycast_sh4_trace(
            "interpreter-start",
            flycast_diag_ops, next_pc);
#endif
#ifdef __vita__
    unsigned vitaSliceCount = 0;
    unsigned vitaExecutedCount = 0;
    bool vitaFetchEntered = false;
    bool vitaFetchReturned = false;
    bool vitaExceptionSeen = false;
    vita_sh4_interpreter_trace("I01 interpreter entered");
#endif
	RestoreHostRoundingMode();
#ifdef __vita__
    vita_sh4_interpreter_trace("I4 rounding ok");
#endif

	try {
		do
		{
			try {
				do
				{
					#ifdef __vita__
                        if (vitaExecutedCount == 1 && !vitaFetchEntered) {
                            vitaFetchEntered = true;
                            vita_sh4_interpreter_trace("I5 second fetch");
                        }
#endif
                        u32 op = ReadNexOp();


// FLYCAST_SH4_EXIT_V1
#if 0 // V4_PERFORMANCE_DISABLE_FLYCAST_SH4_EXIT_V1
{
    static bool exit_started = false;
    static unsigned exit_remaining = 0;
    static FILE* exit_file = nullptr;

    const u32 exit_pc = next_pc - 2;

    if (!exit_started &&
        exit_pc == 0x8C02013C)
    {
        exit_started = true;
        exit_remaining = 256;

        exit_file = fopen(
            "ux0:data/flycast-sh4-exit.log", "w");

        if (exit_file)
        {
            fprintf(exit_file,
                "=== SH4 VRAM LOOP EXIT DETECTED ===\n");

            fprintf(exit_file,
                "START PC=%08X R12=%08X R13=%08X "
                "R14=%08X SR=%08X PEND=%08X\n",
                (unsigned int)exit_pc,
                (unsigned int)r[12],
                (unsigned int)r[13],
                (unsigned int)r[14],
                (unsigned int)sr.status,
                (unsigned int)Sh4cntx.interrupt_pend);

            fflush(exit_file);
        }
    }

    if (exit_remaining > 0)
    {
        if (exit_file)
        {
            fprintf(exit_file,
                "STEP=%03u PC=%08X OP=%04X "
                "R0=%08X R4=%08X R5=%08X "
                "R12=%08X R13=%08X R14=%08X "
                "R15=%08X SR=%08X PEND=%08X "
                "SCHED=%d\n",
                257u - exit_remaining,
                (unsigned int)exit_pc,
                (unsigned int)op,
                (unsigned int)r[0],
                (unsigned int)r[4],
                (unsigned int)r[5],
                (unsigned int)r[12],
                (unsigned int)r[13],
                (unsigned int)r[14],
                (unsigned int)r[15],
                (unsigned int)sr.status,
                (unsigned int)Sh4cntx.interrupt_pend,
                (int)Sh4cntx.sh4_sched_next);

            fflush(exit_file);
        }

        --exit_remaining;

        if (exit_remaining == 0 && exit_file)
        {
            fprintf(exit_file,
                "=== SH4 EXIT TRACE COMPLETE ===\n");

            fclose(exit_file);
            exit_file = nullptr;
        }
    }
}
#endif




// FLYCAST_SH4_AFTER_EXIT_V3
#if 0 // V4_PERFORMANCE_DISABLE_FLYCAST_SH4_AFTER_EXIT_V3
{
    static bool active = false;
    static unsigned long long count = 0;
    static unsigned long long next_sample = 1;
    static unsigned long long start_us = 0;

    static u32 last_region = 0;
    static u32 last_from = 0;
    static u32 last_to = 0;
    static unsigned int region_changes = 0;


    const u32 pc = next_pc - 2;

    // V3_PROBE_V1
    static bool probe_entered = false;

    if (!probe_entered)
    {
        probe_entered = true;

        FILE* d = fopen(
            "ux0:data/flycast-sh4-diag.log", "a");

        if (d)
        {
            fprintf(d,
                "V3-PROBE ENTER PC=%08X\n",
                (unsigned int)pc);
            fclose(d);
        }
    }


    if (!active && pc == 0x8C02013C)
    {
        FILE* d = fopen(
            "ux0:data/flycast-sh4-diag.log", "a");

        if (d)
        {
            fprintf(d,
                "V3-PROBE TRIGGER PC=%08X\n",
                (unsigned int)pc);
            fclose(d);
        }

        active = true;
        start_us = sceKernelGetProcessTimeWide();
        last_region = pc & 0xFFFFF000U;
        last_from = last_region;
        last_to = last_region;

        FILE* f = fopen(
            "ux0:data/flycast-sh4-after-exit-v3.log", "w");

        if (f)
        {
            fprintf(f,
                "=== SH4 AFTER EXIT V3 START ===\n");
            fclose(f);
        }
    }

    if (active && count < 100000000ULL)
    {
        ++count;

        const u32 region = pc & 0xFFFFF000U;

        if (region != last_region)
        {
            ++region_changes;
            last_from = last_region;
            last_to = region;
            last_region = region;
        }

        if (count == next_sample)
        {
            unsigned long long now_us =
                sceKernelGetProcessTimeWide();

            unsigned long long elapsed_ms =
                now_us >= start_us
                ? (now_us - start_us) / 1000ULL
                : 0ULL;

            const char* log_path =
                count >= 1000000ULL
                ? "ux0:data/flycast-sh4-after-exit-v3-part2.log"
                : "ux0:data/flycast-sh4-after-exit-v3.log";

            const char* log_mode =
                count == 1000000ULL ? "w" : "a";

            FILE* f = fopen(log_path, log_mode);

            if (f)
            {
                fprintf(f,
                    "OPS=%llu TIME_MS=%llu "
                    "PC=%08X OP=%04X "
                    "REGION=%08X CHANGES=%u "
                    "LAST=%08X>%08X "
                    "R0=%08X R4=%08X R5=%08X "
                    "R12=%08X R13=%08X "
                    "R14=%08X R15=%08X "
                    "SR=%08X PEND=%08X "
                    "SCHED=%d\n",
                    count,
                    elapsed_ms,
                    (unsigned int)pc,
                    (unsigned int)op,
                    (unsigned int)region,
                    region_changes,
                    (unsigned int)last_from,
                    (unsigned int)last_to,
                    (unsigned int)r[0],
                    (unsigned int)r[4],
                    (unsigned int)r[5],
                    (unsigned int)r[12],
                    (unsigned int)r[13],
                    (unsigned int)r[14],
                    (unsigned int)r[15],
                    (unsigned int)sr.status,
                    (unsigned int)Sh4cntx.interrupt_pend,
                    (int)Sh4cntx.sh4_sched_next);

                fclose(f);
            }

            region_changes = 0;

            if (next_sample < 65536ULL)
                next_sample *= 2ULL;
            else if (next_sample < 100000ULL)
                next_sample = 100000ULL;
            else if (next_sample < 1000000ULL)
                next_sample += 100000ULL;
            else if (next_sample < 2000000ULL)
                next_sample += 10000ULL;
            else if (next_sample < 10000000ULL)
                next_sample += 100000ULL;
            else
                next_sample += 1000000ULL;
        }
    }
}
#endif

// FLYCAST_SH4_LOOP_V1
#if 0 // V4_PERFORMANCE_DISABLE_FLYCAST_SH4_LOOP_V1
{
    const u32 pc = next_pc - 2;
    const bool region_a =
        pc >= 0x8C021720 && pc <= 0x8C021760;
    const bool region_b =
        pc >= 0x8C020110 && pc <= 0x8C020150;

    if (region_a || region_b)
    {
        static unsigned long long hits_a = 0;
        static unsigned long long hits_b = 0;

        unsigned long long& hits =
            region_a ? hits_a : hits_b;
        ++hits;

        if (hits <= 64 ||
            (hits <= 15000000ULL &&
             hits % 500000ULL == 0))
        {
            FILE* f = fopen(
                "ux0:data/flycast-sh4-loop.log", "a");

            if (f)
            {
                if (hits == 1)
                {
                    const u32 base = region_a ?
                        0x8C021720 : 0x8C020110;

                    fprintf(f,
                        "=== CODE REGION %c ===\n",
                        region_a ? 'A' : 'B');

                    for (u32 addr = base;
                         addr <= base + 0x40;
                         addr += 2)
                    {
                        fprintf(f,
                            "CODE %08X %04X\n",
                            (unsigned int)addr,
                            (unsigned int)IReadMem16(addr));
                    }
                }

                fprintf(f,
                    "LOOP %c HITS=%llu PC=%08X OP=%04X "
                    "SR=%08X PEND=%08X SCHED=%d\n",
                    region_a ? 'A' : 'B',
                    hits,
                    (unsigned int)pc,
                    (unsigned int)op,
                    (unsigned int)sr.status,
                    (unsigned int)Sh4cntx.interrupt_pend,
                    (int)Sh4cntx.sh4_sched_next);

                for (int i = 0; i < 16; i += 4)
                {
                    fprintf(f,
                        "REG R%02d=%08X R%02d=%08X "
                        "R%02d=%08X R%02d=%08X\n",
                        i, (unsigned int)r[i],
                        i + 1, (unsigned int)r[i + 1],
                        i + 2, (unsigned int)r[i + 2],
                        i + 3, (unsigned int)r[i + 3]);
                }

                fclose(f);
            }
        }
    }
}
#endif

#if defined(__vita__)
    ++flycast_diag_ops;
    if (flycast_diag_ops <= 256000000ULL &&
        flycast_diag_ops % 2000000ULL == 0)
        flycast_sh4_trace(
            "interpreter-pc",
            flycast_diag_ops, next_pc - 2);
#endif
#ifdef __vita__
                        if (vitaExecutedCount == 1 && !vitaFetchReturned) {
                            vitaFetchReturned = true;
                            char vitaOpcodeInfo[64];
                            std::snprintf(
                                vitaOpcodeInfo,
                                sizeof(vitaOpcodeInfo),
                                "I6 PC=%08X OP=%04X DESC=%.16s",
                                (unsigned int)(next_pc - 2),
                                (unsigned int)op,
                                OpDesc[op]->diss
                            );
                            vita_sh4_interpreter_trace(vitaOpcodeInfo);
                        }
#endif

					ExecuteOpcode(op);
#ifdef __vita__
                        ++vitaExecutedCount;
                        if (vitaExecutedCount == 1)
                            vita_sh4_interpreter_trace("I7 execute ok");
                        else if (vitaExecutedCount == 2)
                            vita_sh4_interpreter_trace("I8 2 opcodes");
#endif
				} while (p_sh4rcb->cntx.cycle_counter > 0);
				p_sh4rcb->cntx.cycle_counter += SH4_TIMESLICE;
				UpdateSystem_INTC();
#ifdef __vita__
            ++vitaSliceCount;
            if (vitaSliceCount == 1)
                vita_sh4_interpreter_trace("I02 1 slice");
            else if (vitaSliceCount == 100)
                vita_sh4_interpreter_trace("I03 100 slices");
#endif
			} catch (const SH4ThrownException& ex) {
#ifdef __vita__
                    if (!vitaExceptionSeen) {
                        vitaExceptionSeen = true;
                        vita_sh4_interpreter_trace("I9 exception");
                    }
#endif
				Do_Exception(ex.epc, ex.expEvn, ex.callVect);
				p_sh4rcb->cntx.cycle_counter -= CPU_RATIO * 5;	// an exception requires the instruction pipeline to drain, so approx 5 cycles
			}
		} while (sh4_int_bCpuRun);
	} catch (const debugger::Stop&) {
	}

	sh4_int_bCpuRun = false;
}

static void Sh4_int_Stop()
{
	sh4_int_bCpuRun = false;
}

static void Sh4_int_Step()
{
	verify(!sh4_int_bCpuRun);

	RestoreHostRoundingMode();
	try {
		u32 op = ReadNexOp();
		ExecuteOpcode(op);
	} catch (const SH4ThrownException& ex) {
		Do_Exception(ex.epc, ex.expEvn, ex.callVect);
		p_sh4rcb->cntx.cycle_counter -= CPU_RATIO * 5;	// an exception requires the instruction pipeline to drain, so approx 5 cycles
	} catch (const debugger::Stop&) {
	}
}

static void Sh4_int_Reset(bool hard)
{
	verify(!sh4_int_bCpuRun);

	if (hard)
	{
		int schedNext = p_sh4rcb->cntx.sh4_sched_next;
		memset(&p_sh4rcb->cntx, 0, sizeof(p_sh4rcb->cntx));
		p_sh4rcb->cntx.sh4_sched_next = schedNext;
	}
	next_pc = 0xA0000000;

	memset(r,0,sizeof(r));
	memset(r_bank,0,sizeof(r_bank));

	gbr=ssr=spc=sgr=dbr=vbr=0;
	mac.full=pr=fpul=0;

	sh4_sr_SetFull(0x700000F0);
	old_sr.status=sr.status;
	UpdateSR();

	fpscr.full = 0x00040001;
	old_fpscr=fpscr;
	UpdateFPSCR();
	icache.Reset(hard);
	ocache.Reset(hard);
	p_sh4rcb->cntx.cycle_counter = SH4_TIMESLICE;

	INFO_LOG(INTERPRETER, "Sh4 Reset");
}

static bool Sh4_int_IsCpuRunning()
{
	return sh4_int_bCpuRun;
}

//TODO : Check for valid delayslot instruction
void ExecuteDelayslot()
{
	try {
		u32 op = ReadNexOp();

		ExecuteOpcode(op);
	} catch (SH4ThrownException& ex) {
		AdjustDelaySlotException(ex);
		throw ex;
	} catch (const debugger::Stop& e) {
		next_pc -= 2;	// break on previous instruction
		throw e;
	}
}

void ExecuteDelayslot_RTE()
{
	try {
		ExecuteDelayslot();
	} catch (const SH4ThrownException&) {
		throw FlycastException("Fatal: SH4 exception in RTE delay slot");
	}
}

// every SH4_TIMESLICE cycles

#if defined(__vita__) && FEAT_SHREC == DYNAREC_JIT
// V51_RUNTIME - Echantillonnage des cycles SH4
void fly_v51_snapshot(unsigned long long,
                       unsigned long long);
#endif

int UpdateSystem()
{
#if defined(__vita__) && FEAT_SHREC == DYNAREC_JIT
    static unsigned long long v51_slices = 0;

    ++v51_slices;

    if (v51_slices == 1 ||
        (v51_slices % 4096ULL) == 0)
    {
        fly_v51_snapshot(
            v51_slices,
            static_cast<unsigned long long>(
                sh4_sched_now64()));
    }
#endif

#if defined(__vita__)
    static unsigned long long flycast_diag_slices = 0;
    ++flycast_diag_slices;
    if (flycast_diag_slices == 1 ||
        (flycast_diag_slices <= 2097152ULL &&
         flycast_diag_slices % 16384ULL == 0))
        flycast_sh4_trace(
            "scheduler",
            flycast_diag_slices, next_pc);
#endif
	Sh4cntx.sh4_sched_next -= SH4_TIMESLICE;
	if (Sh4cntx.sh4_sched_next < 0)
		sh4_sched_tick(SH4_TIMESLICE);

	return Sh4cntx.interrupt_pend;
}

int UpdateSystem_INTC()
{
	if (UpdateSystem())
		return UpdateINTC();
	else
		return 0;
}

static void sh4_int_resetcache() {
}

static void Sh4_int_Init()
{
	static_assert(sizeof(Sh4cntx) == 448, "Invalid Sh4Cntx size");

	memset(&p_sh4rcb->cntx, 0, sizeof(p_sh4rcb->cntx));
}

static void Sh4_int_Term()
{
	Sh4_int_Stop();
	INFO_LOG(INTERPRETER, "Sh4 Term");
}

void Get_Sh4Interpreter(sh4_if* cpu)
{
	cpu->Run = Sh4_int_Run;
	cpu->Stop = Sh4_int_Stop;
	cpu->Step = Sh4_int_Step;
	cpu->Reset = Sh4_int_Reset;
	cpu->Init = Sh4_int_Init;
	cpu->Term = Sh4_int_Term;
	cpu->IsCpuRunning = Sh4_int_IsCpuRunning;

	cpu->ResetCache = sh4_int_resetcache;
}
