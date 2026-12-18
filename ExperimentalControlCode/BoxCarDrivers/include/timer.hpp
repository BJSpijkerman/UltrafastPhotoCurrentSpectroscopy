

#ifndef TIMER_HPP
#define TIMER_HPP

#include <cstdint>
#include "mmio.hpp"
#include "interrupts.hpp"

namespace esp32::hal {

enum class TimerMode : uint8_t
{
	OneShot,
	Periodic
};

namespace detail {

// Timer Group Base Addresses
constexpr uintptr_t TIMG_BASES[2] = {
	0x3FF5F000,	// TIMG0
	0x3FF60000	// TIMG1
};

// Per-Timer Register Block Offsets (Timer 0 = 0x0000, Timer 1 = 0x0024
constexpr uintptr_t TIMG_TIMER_STRIDE = 0x0024;

// Register offsets relative to timer block base
constexpr uintptr_t TxCONFIG_OFFSET  = 0x0000;
constexpr uintptr_t TxLO_OFFSET      = 0x0004;
constexpr uintptr_t TxHI_OFFSET      = 0x0008;
constexpr uintptr_t TxUPDATE_OFFSET  = 0x000C;
constexpr uintptr_t TxALARMLO_OFFSET = 0x0010;
constexpr uintptr_t TxALARMHI_OFFSET = 0x0014;
constexpr uintptr_t TxLOADLO_OFFSET  = 0x0018;
constexpr uintptr_t TxLOADHI_OFFSET  = 0x001C;
constexpr uintptr_t TxLOAD_OFFSET    = 0x0020;

// Group-level interrupt registers (relative to TIMGn base)
constexpr uintptr_t TIMG_INT_ENA_OFFSET = 0x0098;
constexpr uintptr_t TIMG_INT_RAW_OFFSET = 0x009C;
constexpr uintptr_t TIMG_INT_ST_OFFSET  = 0x00A0;
constexpr uintptr_t TIMG_INT_CLR_OFFSET = 0x00A4;

// TxCONFIG bitfields
constexpr uint32_t Tx_ALARM_EN       = (1U << 10);	// Enable alarm match (cleared by HW on match)
constexpr uint32_t Tx_LEVEL_INT_EN  = (1U << 11);	// Level-triggered interrupt output
constexpr uint32_t Tx_EDGE_INT_EN   = (1U << 12);	// Edge-triggered interrupt output
constexpr uint32_t Tx_DIVIDER_SHIFT = 13;		// Bits [28:13]: 16-bit prescaler (2..65536, 0=65536)
constexpr uint32_t Tx_DIVIDER_MASK  = (0xFFFFU << 13);
constexpr uint32_t Tx_AUTORELOAD    = (1U << 29);	// Reload TxLOAD on alarm match
constexpr uint32_t Tx_INCREASE      = (1U << 30);	// 1 = count up, 0 = count down
constexpr uint32_t Tx_EN            = (1U << 31);	// Enable counter

// 40 MHz APB_CLK crystal frequency (default without 2nd-stage PPL boost)
constexpr uint32_t TIMER_APB_CLK_HZ = 40'000'000U;

using TimerIsrCallback = void(*)();
inline TimerIsrCallback timer_isr_table[2][2] = {};

template <uint8_t Group, uint8_t Index>
inline void timer_dispatch_isr()
{
	constexpr uintptr_t group_base = TIMG_BASES[Group];
	constexpr uintptr_t cfg_reg    = group_base + (Index * TIMG_TIMER_STRIDE) + TxCONFIG_OFFSET;
	constexpr uintptr_t clr_reg    = group_base + TIMG_INT_CLR_OFFSET;
	constexpr uintptr_t int_bit    = (1U << Index);

	// Clear peripheral interrupt status bit
	mmio_write(clr_reg, int_bit);

	// If Periodic mode (AUTORELOAD is set), re-arm ALARM_EN (hardware clear it on fire)
	uint32_t cfg = mmio_read(cfg_reg);
	if (cfg & Tx_AUTORELOAD)
	{
		mmio_write(cfg_reg, cfg | Tx_ALARM_EN);
	}

	// Invoke user callback
	if (timer_isr_table[Group][Index])
	{
		timer_isr_table[Group][Index]();
	}
}

} // namespace detail

template <uint8_t Group, uint8_t Index>
class Timer
{
	static_assert(Group < 2, "ESP32 Timer Group must be 0 or 1.");
	static_assert(Index < 2, "ESP32 Timer Index within a group must be 0 or 1.");

	static constexpr uintptr_t group_base  = detail::TIMG_BASES[Group];
	static constexpr uintptr_t timer_base  = group_base + (Index * detail::TIMG_TIMER_STRIDE);

	static constexpr uintptr_t config_reg  = timer_base + detail::TxCONFIG_OFFSET;
	static constexpr uintptr_t lo_reg      = timer_base + detail::TxLO_OFFSET;
	static constexpr uintptr_t hi_reg      = timer_base + detail::TxHI_OFFSET;
	static constexpr uintptr_t update_reg  = timer_base + detail::TxUPDATE_OFFSET;
	static constexpr uintptr_t alarmlo_reg = timer_base + detail::TxALARMLO_OFFSET;
	static constexpr uintptr_t alarmhi_reg = timer_base + detail::TxALARMHI_OFFSET;
	static constexpr uintptr_t loadlo_reg  = timer_base + detail::TxLOADLO_OFFSET;
	static constexpr uintptr_t loadhi_reg  = timer_base + detail::TxLOADHI_OFFSET;
	static constexpr uintptr_t load_reg    = timer_base + detail::TxLOAD_OFFSET;

	static constexpr uintptr_t int_ena_reg = group_base + detail::TIMG_INT_ENA_OFFSET;
	static constexpr uintptr_t int_clr_reg = group_base + detail::TIMG_INT_CLR_OFFSET;
	static constexpr uint32_t  int_bit     = (1U << Index);

	static constexpr InterruptSource intr_source = []() constexpr -> InterruptSource
	{
		if constexpr (Group == 0 && Index == 0) return InterruptSource::Tg0T0;
		if constexpr (Group == 0 && Index == 1) return InterruptSource::Tg0T1;
		if constexpr (Group == 1 && Index == 0) return InterruptSource::Tg1T0;
		return InterruptSource::Tg1T1;
	}();

	static constexpr uint8_t cpu_intr_line = (Index == 0)
		? detail::CPU_INTR_TIMER0
		: detail::CPU_INTR_TIMER1;

public:
	// Initialize timer with a 16-bit prescaler divider (2..65536)
	// At 40 MHz APB_CLK: divider = 40 -> 1 tick = 1 us; divider = 2 -> 1 tick = 50 ns
	template <uint32_t Divider = 40, TimerMode Mode = TimerMode::Periodic>
	static void init()
	{
		static_assert(Divider >= 2 && Divider <= 65536, "ESP32 hardware timer must be between 2 and 65536.");

		// Stop timer and clear any pending interrupts
		detail::mmio_write(config_reg, 0);
		detail::mmio_clear_bits(int_ena_reg, int_bit);
		detail::mmio_write(int_clr_reg, int_bit);

		// Reset 64-bit counter load value to 0 and trigger rreload
		detail::mmio_write(loadlo_reg, 0);
		detail::mmio_write(loadhi_reg, 0);
		detail::mmio_write(load_reg, 1);

		constexpr uint32_t div_bits = ((Divider == 65536 ? 0U : Divider) & 0xFFFFU) << detail::Tx_DIVIDER_SHIFT;
		constexpr uint32_t reload_bit = (Mode == TimerMode::Periodic) ? detail::Tx_AUTORELOAD : 0U;

		// Count up, level-triggered interrupt ready, stopped until start()
		uint32_t cfg = detail::Tx_INCREASE | detail::Tx_LEVEL_INT_EN | div_bits | reload_bit;
		detail::mmio_write(config_reg, cfg);
	}

	static void start()
	{
		detail::mmio_set_bits(config_reg, detail::Tx_EN);
	}

	static void stop()
	{
		detail::mmio_clear_bits(config_reg, detail::Tx_EN);
	}

	static void reset()
	{
		detail::mmio_write(loadlo_reg, 0);
		detail::mmio_write(loadhi_reg, 0);
		detail::mmio_write(load_reg, 1);
	}

	// Atomically latch and read the 64-bit counter value in ticks
	static uint64_t ticks()
	{
		detail::mmio_write(update_reg, 1);
		uint32_t lo = detail::mmio_read(lo_reg);
		uint32_t hi = detail::mmio_read(hi_reg);
		return (static_cast<uint64_t>(hi) << 32) | lo;
	}

	// Blocking microsecond delay using harware ticks (assumes 1 MHz / 1us tick rate)
	static void delay_us(uint32_t us)
	{
		uint64_t start_tick = ticks();
		while ((ticks() - start_tick) < us)
		{
			asm volatile("nop");
		}
	}

	// Set 64-bit alarm threshold in timer ticks and attach ISR
	static void attach_alarm(uint64_t alarm_ticks, detail::TimerIsrCallback handler)
	{
		detail::timer_isr_table[Group][Index] = handler;

		// Disarm alarm while updating 64-bit threshold
		detail::mmio_clear_bits(config_reg, detail::Tx_ALARM_EN);
		detail::mmio_write(int_clr_reg, int_bit);

		detail::mmio_write(alarmlo_reg, static_cast<uint32_t>(alarm_ticks & 0xFFFFFFFFULL));
		detail::mmio_write(alarmhi_reg, static_cast<uint32_t>(alarm_ticks >> 32));

		// Route peripheral interrupt source to PRO_CPU Level-1 interrupt line
		InterruptController::attach_cpu_interrupt(
				intr_source,
				cpu_intr_line,
				&detail::timer_dispatch_isr<Group, Index>
				);

		// Enable group timer interrupt and arm alarm
		detail::mmio_set_bits(int_ena_reg, int_bit);
		detail::mmio_set_bits(config_reg, detail::Tx_ALARM_EN);
	}

	// Fast ISR-safe alarm update (assumes attach_alarm was already called once at init)
	static void rearm_alarm(uint64_t alarm_ticks)
	{
		detail::mmio_clear_bits(config_reg, detail::Tx_ALARM_EN | detail::Tx_EN);
		detail::mmio_write(int_clr_reg, int_bit);

		detail::mmio_write(loadlo_reg, 0);
		detail::mmio_write(loadhi_reg, 0);
		detail::mmio_write(load_reg, 1);

		detail::mmio_write(alarmlo_reg, static_cast<uint32_t>(alarm_ticks & 0xFFFFFFFFULL));
		detail::mmio_write(alarmhi_reg, static_cast<uint32_t>(alarm_ticks >> 32));

		detail::mmio_set_bits(config_reg, detail::Tx_ALARM_EN | detail::Tx_EN);
	}

	static void detach_alarm()
	{
		detail::mmio_clear_bits(config_reg, detail::Tx_ALARM_EN);
		detail::mmio_clear_bits(int_ena_reg, int_bit);
		detail::mmio_write(int_clr_reg, int_bit);
		detail::timer_isr_table[Group][Index] = nullptr;
	}
};

using Timer0_0 = Timer<0, 0>;	// TIMG0 Timer 0
using Timer0_1 = Timer<0, 1>;	// TIMG0 Timer 1
using Timer1_0 = Timer<1, 0>;	// TIMG1 Timer 0
using Timer1_1 = Timer<1, 1>;	// TIMG1 TImer 1

} // namespace esp32::hal

#endif
