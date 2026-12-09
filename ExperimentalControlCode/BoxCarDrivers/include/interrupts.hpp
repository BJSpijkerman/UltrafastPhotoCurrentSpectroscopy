

#ifndef INTERRUPTS_HPP
#define INTERRUPTS_HPP

#include <cstdint>
#include "mmio.hpp"

extern "C" uint32_t _vectors_start;

namespace esp32::hal {

enum class InterruptSource : uint8_t
{
	GpioPro = 22,	// ETS_GPIO_INTR_SOURCE (GPIO interrupt to PRO_CPU)
	Tg0T0   = 14,	// ETS_TG0_T0_LEVEL_INTR_SOURCE (TIMG0 Timer 0)
	Tg0T1   = 15,	// ETS_TG0_T1_LEVEL_INTR_SOURCE (TIMG0 Timer 1)
	Tg1T0   = 16,	// ETS_TG1_T0_LEVEL_INTR_SOURCE (TIMG1 Timer 0)
	Tg1T1   = 17	// ETS_TG1_T1_LEVEL_INTR_SOURCE (TIMG1 Timer 1)
};

namespace detail
{

// PRO_CPU Interrupt Matrix Base (maps peripheral source -> CPU interrupt 0..31)
constexpr uintptr_t DPORT_PRO_INTR_MAP_BASE = 0x3FF00104;

// Free Level-1 external CPU interrupt lines on Xtensa LX6
constexpr uint8_t CPU_INTR_GPIO   = 9;
constexpr uint8_t CPU_INTR_TIMER0 = 10;
constexpr uint8_t CPU_INTR_TIMER1 = 12;

using IsrCallback = void(*)();
inline IsrCallback cpu_isr_table[32] = {};

} // namespace detail

class InterruptController
{
public:
	static void init()
	{
		// Dissable global interrupts while installing VECBASE (PS.INTLEVEL = 15)
		uint32_t old_ps;
		asm volatile("rsil %0, 15" : "=a"(old_ps));

		// Point VECBASE to 1024-byte aligned vector table at 0x40080000
		uintptr_t vecbase = reinterpret_cast<uintptr_t>(&_vectors_start);
		asm volatile("wsr.vecbase %0\n"
				"rsync\n" : : "a"(vecbase));

		// Clear any stale edge-triggered CPU interrupts and mask all lines initially
		uint32_t zero = 0;
		uint32_t all  = 0xFFFFFFFFU;
		asm volatile("wsr.intenable %0\n"
				"wsr.intclear %1\n"
				"rsync\n" : : "a"(zero), "a"(all));

		// Enable global interrupts (PS.INTLEVEL = 0)
		asm volatile("rsil %0, 0" : "=a"(old_ps));
	}

	static void attach_cpu_interrupt(InterruptSource source, uint8_t cpu_intr, detail::IsrCallback handler)
	{
		if (cpu_intr >= 32)
		{
			return;
		}

		detail::cpu_isr_table[cpu_intr] = handler;

		// Map peripheral interrupt source to the chosen PRO_CPU interrupt line
		uintptr_t map_reg = detail::DPORT_PRO_INTR_MAP_BASE + (4U * static_cast<uint8_t>(source));
		detail::mmio_write(map_reg, cpu_intr);

		// Enable that CPU interrupt bit in Xtensa INTENABLE
		uint32_t intenable;
		asm volatile("rsr.intenable %0" : "=a"(intenable));
		intenable |= (1U << cpu_intr);
		asm volatile("wsr.intenable %0\n"
				"rsync\n" : : "a"(intenable));
	}

	static void disable_all()
	{
		uint32_t old_ps;
		asm volatile("rsil %0, 15" : "=a"(old_ps));
	}

	static void enable_all()
	{
		uint32_t old_ps;
		asm volatile("rsil %0, 0" : "=a"(old_ps));
	}
};

extern "C" __attribute__((used)) inline void xtensa_level1_dispatch()
{
	uint32_t status;
	uint32_t enabled;
	asm volatile("rsr.interrupt %0" : "=a"(status));
	asm volatile("rsr.intenable %0" : "=a"(enabled));

	uint32_t pending = status & enabled;
	while (pending != 0)
	{
		uint32_t bit = static_cast<uint32_t>(__builtin_ctz(pending));
		uint32_t mask = (1U << bit);

		// Acknowlede edge-triggered CPU interrupt bit before invoking handler
		asm volatile("wsr.intclear %0\n"
				"rsync\n" : : "a"(mask));

		if (detail::cpu_isr_table[bit])
		{
			detail::cpu_isr_table[bit]();
		}

		pending &= ~mask;
	}
}

} // namespace esp::hal

// Xtensa LX6 Vector Table placed at VECBASE (0x40080000)
// Level-1 Interrupt Vector sits at VECBASE + 0x340
asm(
	".section .vectors, \"ax\"\n"
	".align 1024\n"
	".global _xtensa_vecbase\n"
	"_xtensa_vecbase:\n"

	// 0x000: WindowOverflow4
	".org _xtensa_vecbase + 0x000\n"
	"j .\n"

	// 0x040: WindowUnderflow4
	".org _xtensa_vecbase + 0x040\n"
	"j .\n"

	// 0x080: WindowOverflow8
	".org _xtensa_vecbase + 0x080\n"
	"j .\n"

	// 0x0C0: WindowUnderflow8
	".org _xtensa_vecbase + 0x0C0\n"
	"j .\n"

	// 0x100: WindowOverflow12
	".org _xtensa_vecbase + 0x100\n"
	"j .\n"

	// 0x140: WindowUnderflow12
	".org _xtensa_vecbase + 0x140\n"
	"j .\n"

	// 0x180: Level2InterruptVector
	".org _xtensa_vecbase + 0x180\n"
	"rfi 2\n"

	// 0x1C0: Level3InterruptVector
	".org _xtensa_vecbase + 0x1C0\n"
	"rfi 3\n"

	// 0x200: Level4InterruptVector
	".org _xtensa_vecbase + 0x200\n"
	"rfi 4\n"

	// 0x240: Level5InterruptVector
	".org _xtensa_vecbase + 0x240\n"
	"rfi 5\n"

	// 0x280: DebugExceptionVector
	".org _xtensa_vecbase + 0x280\n"
	"rfi 6\n"

	// 0x2C0: NMIExceptionVector
	".org _xtensa_vecbase + 0x2C0\n"
	"rfi 7\n"

	// 0x300: KernelExceptionVector
	".org _xtensa_vecbase + 0x300\n"
	"j .\n"

	// 0x340: UserExceptionVector (Handles Level-1 Interrupts when EXCCAUSE == 4)
	".org _xtensa_vecbase + 0x340\n"
	"wsr.excsave1 a0\n"
	"j _xtensa_level1_entry\n"

	// 0x3C0: DoubleExceptionVector
	".org _xtensa_vecbase + 0x3C0\n"
	"j .\n"

	".text\n"
	".align 4\n"
	"_xtensa_level1_entry:\n"
	"addi a1, a1, -64\n"
	"s32i a2,  a1, 0\n"
	"s32i a3,  a1, 4\n"
	"s32i a4,  a1, 8\n"
	"s32i a5,  a1, 12\n"
	"s32i a6,  a1, 16\n"
	"s32i a7,  a1, 20\n"
	"s32i a8,  a1, 24\n"
	"s32i a9,  a1, 28\n"
	"s32i a10, a1, 32\n"
	"s32i a11, a1, 36\n"
	"s32i a12, a1, 40\n"
	"s32i a13, a1, 44\n"
	"s32i a14, a1, 48\n"
	"s32i a15, a1, 52\n"
	"rsr.sar a2\n"
	"s32i a2,  a1, 56\n"
	"rsr.excsave1 a2\n"
	"s32i a2,  a1, 60\n"

	"call0 xtensa_level1_dispatch\n"

	"l32i a2,  a1, 56\n"
	"wsr.sar a2\n"
	"l32i a0,  a1, 60\n"
	"l32i a2,  a1, 0\n"
	"l32i a3,  a1, 4\n"
	"l32i a4,  a1, 8\n"
	"l32i a5,  a1, 12\n"
	"l32i a6,  a1, 16\n"
	"l32i a7,  a1, 20\n"
	"l32i a8,  a1, 24\n"
	"l32i a9,  a1, 28\n"
	"l32i a10, a1, 32\n"
	"l32i a11, a1, 36\n"
	"l32i a12, a1, 40\n"
	"l32i a13, a1, 44\n"
	"l32i a14, a1, 48\n"
	"l32i a15, a1, 52\n"
	"addi a1, a1, 64\n"
	"rfe\n"
);

#endif
