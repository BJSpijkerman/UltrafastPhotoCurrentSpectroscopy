#include <cstdint>
#include "freestanding_mem.hpp"
#include "gpio.hpp"
#include "interrupts.hpp"
#include "timer.hpp"
#include "uart.hpp"

using esp32::hal::Gpio;
using esp32::hal::InterruptController;
using esp32::hal::PinInterrupt;
using esp32::hal::PinMode;
using esp32::hal::Timer0_0;
using esp32::hal::Timer0_1;
using esp32::hal::TimerMode;
using esp32::hal::Uart0;

namespace {

constexpr uintptr_t TIMG0_WDTCONFIG0     = 0x3FF5F048;
constexpr uintptr_t TIMG0_WDTWPROTECT    = 0x3FF5F064;
constexpr uintptr_t RTC_CNTL_WDTCONFIG0  = 0x3FF4808C;
constexpr uintptr_t RTC_CNTL_WDTWPROTECT = 0x3FF480A4;
constexpr uint32_t  WDT_WRITE_KEY        = 0x50D83AA1;

// Shared state modified inside hardware ISRs (zeroed in app_main via .bss clear)
volatile uint32_t g_boot_falling_count = 0;
volatile uint32_t g_periodic_isr_count = 0;
volatile uint32_t g_oneshot_gate_count = 0;
volatile bool     g_periodic_blink_en  = false;

void disable_watchdogs()
{
	*reinterpret_cast<volatile uint32_t*>(TIMG0_WDTWPROTECT) = WDT_WRITE_KEY;
	*reinterpret_cast<volatile uint32_t*>(TIMG0_WDTCONFIG0)  = 0;

	*reinterpret_cast<volatile uint32_t*>(RTC_CNTL_WDTWPROTECT) = WDT_WRITE_KEY;
	*reinterpret_cast<volatile uint32_t*>(RTC_CNTL_WDTCONFIG0)  = 0;
}

bool str_eq(const char* a, const char* b)
{
	while (*a && *b)
	{
		if (*a++ != *b++)
		{
			return false;
		}
	}
	return *a == *b;
}

void print_result(const char* label, bool passed)
{
	Uart0::write("  [");
	Uart0::write(passed ? "PASS" : "FAIL");
	Uart0::write("] ");
	Uart0::write_line(label);
}

// GPIO ISR: Falling edge on onboard BOOT button (GPIO 0)
void on_boot_falling_edge()
{
	g_boot_falling_count = g_boot_falling_count + 1;
	Gpio<2>::toggle();
}

// TIMG0 Timer 0 ISR: Periodic alarm callback
void on_timer0_periodic()
{
	g_periodic_isr_count = g_periodic_isr_count + 1;
	if (g_periodic_blink_en)
	{
		Gpio<33>::toggle();
	}
}

// TIMG0 Timer 1 ISR: One-shot boxcar gate close callback
void on_boxcar_gate_end()
{
	Gpio<2>::set_low();
	Timer0_1::stop();
	g_oneshot_gate_count = g_oneshot_gate_count + 1;
}

void run_self_tests()
{
	Uart0::write_line("\n--- Running Bare-Metal HAL Self-Tests ---");

	// 1. GPIO 4 (Lower bank RTC) pull-up / pull-down
	Gpio<4>::init<PinMode::InputPullUp>();
	Timer0_0::delay_us(100);
	bool gpio4_pu = Gpio<4>::read();

	Gpio<4>::init<PinMode::InputPullDown>();
	Timer0_0::delay_us(100);
	bool gpio4_pd = Gpio<4>::read();
	print_result("GPIO 4 (Lower Bank) Pull-Up=1 & Pull-Down=0", gpio4_pu && !gpio4_pd);

	// 2. GPIO 32 (Upper bank RTC) pull-up / pull-down
	Gpio<32>::init<PinMode::InputPullUp>();
	Timer0_0::delay_us(100);
	bool gpio32_pu = Gpio<32>::read();

	Gpio<32>::init<PinMode::InputPullDown>();
	Timer0_0::delay_us(100);
	bool gpio32_pd = Gpio<32>::read();
	print_result("GPIO 32 (Upper Bank) Pull-Up=1 & Pull-Down=0", gpio32_pu && !gpio32_pd);

	// 3. GPIO 2 & GPIO 33 push-pull outputs
	Gpio<2>::init<PinMode::Output>();
	Gpio<2>::set_high();
	Timer0_0::delay_us(50);
	bool gpio2_hi = Gpio<2>::read();
	Gpio<2>::set_low();
	Timer0_0::delay_us(50);
	bool gpio2_lo = Gpio<2>::read();
	print_result("GPIO 2 (Lower Bank) Output High/Low Readback", gpio2_hi && !gpio2_lo);

	Gpio<33>::init<PinMode::Output>();
	Gpio<33>::set_high();
	Timer0_0::delay_us(50);
	bool gpio33_hi = Gpio<33>::read();
	Gpio<33>::toggle();
	Timer0_0::delay_us(50);
	bool gpio33_lo = Gpio<33>::read();
	print_result("GPIO 33 (Upper Bank) Output & Toggle Readback", gpio33_hi && !gpio33_lo);

	// 4. Verify 64-bit monotonic counter progression (1 MHz = 1 us/tick)
	uint64_t t0 = Timer0_0::ticks();
	Timer0_0::delay_us(1000);
	uint64_t dt = Timer0_0::ticks() - t0;
	print_result("TIMG0 Timer 0 Monotonic 1 MHz Counter (1000 us)", dt >= 1000 && dt < 1100);

	// 5. Verify Periodic Timer Interrupt fires cleanly (5 x 2 ms = 10 ms)
	// Use a bounded spin loop because Timer0_0 auto-reloads back to 0 every 2000 ticks
	g_periodic_isr_count = 0;
	Timer0_0::stop();
	Timer0_0::reset();
	Timer0_0::attach_alarm(2000, &on_timer0_periodic);
	Timer0_0::start();

	uint32_t spin = 0;
	while (g_periodic_isr_count < 5 && spin < 2'000'000U)
	{
		++spin;
		asm volatile("nop");
	}
	Timer0_0::detach_alarm();
	print_result("TIMG0 Timer 0 Periodic Hardware Interrupt", g_periodic_isr_count >= 5);

	Uart0::write_line("--- Self-Tests Complete ---\n");
}

} // namespace

extern "C" [[noreturn]] void main_loop()
{
	disable_watchdogs();

	Uart0::init<115200>();
	InterruptController::init();

	// Initialize Timer0_0 at 1 MHz (divider = 40 on 40 MHz APB_CLK -> 1 us/tick)
	Timer0_0::init<40, TimerMode::Periodic>();
	Timer0_0::start();

	// Initialize Timer0_1 at 20 MHz (divider = 2 -> 50 ns/tick) for sub-us boxcar gating
	Timer0_1::init<2, TimerMode::OneShot>();

	Uart0::write_line("\n==============================================");
	Uart0::write_line("ESP32-DevKitC Bare-Metal HAL & Timer Console");
	Uart0::write_line("TIMG0_T0: 1 MHz (1 us) | TIMG0_T1: 20 MHz (50 ns)");
	Uart0::write_line("==============================================");

	run_self_tests();

	// Attach GPIO 0 falling-edge interrupt
	Gpio<0>::init<PinMode::InputPullUp>();
	Gpio<0>::attach_interrupt<PinInterrupt::FallingEdge>(&on_boot_falling_edge);

	// Start a 500 ms (2 Hz) background periodic heartbeat on Timer0_0
	g_periodic_isr_count = 0;
	g_periodic_blink_en  = true;
	Timer0_0::stop();
	Timer0_0::reset();
	Timer0_0::attach_alarm(500'000, &on_timer0_periodic);
	Timer0_0::start();

	Uart0::write_line("Commands:");
	Uart0::write_line("  test   - Re-run GPIO & TIMG0 hardware self-tests");
	Uart0::write_line("  ticks  - Print current 64-bit TIMG0_T0 uptime in microseconds");
	Uart0::write_line("  gate   - Fire a 10 us (200 x 50 ns) one-shot hardware gate on GPIO 2");
	Uart0::write_line("  blink  - Toggle 2 Hz timer-driven square wave on GPIO 33");
	Uart0::write_line("  read   - Read GPIO states and GPIO/Timer ISR counts");

	char cmd[64];
	while (true)
	{
		Uart0::write("\nesp32> ");
		Uart0::read_line(cmd, sizeof(cmd));

		if (str_eq(cmd, "test"))
		{
			Timer0_0::detach_alarm();
			run_self_tests();
			g_periodic_isr_count = 0;
			Timer0_0::stop();
			Timer0_0::reset();
			Timer0_0::attach_alarm(500'000, &on_timer0_periodic);
			Timer0_0::start();
		}
		else if (str_eq(cmd, "ticks"))
		{
			uint32_t us = static_cast<uint32_t>(Timer0_0::ticks());
			Uart0::write("TIMG0_T0 counter (us): ");
			Uart0::write_u32(us);
			Uart0::write_line("");
		}
		else if (str_eq(cmd, "gate"))
		{
			// Open gate on GPIO 2 HIGH, schedule 200-tick (10.0 us) one-shot alarm on Timer0_1
			Timer0_1::stop();
			Timer0_1::reset();
			Timer0_1::attach_alarm(200, &on_boxcar_gate_end);
			Gpio<2>::set_high();
			Timer0_1::start();

			// Bounded spin (~50 us) instead of Timer0_0::delay_us while Timer0_0 auto-reloads
			for (volatile uint32_t i = 0; i < 1000; ++i)
			{
				asm volatile("nop");
			}
			Uart0::write("Fired 10.0 us boxcar gate on GPIO 2. Total gates = ");
			Uart0::write_u32(g_oneshot_gate_count);
			Uart0::write_line("");
		}
		else if (str_eq(cmd, "blink"))
		{
			g_periodic_blink_en = !g_periodic_blink_en;
			Uart0::write("GPIO 33 2 Hz timer output: ");
			Uart0::write_line(g_periodic_blink_en ? "ENABLED" : "DISABLED");
		}
		else if (str_eq(cmd, "read"))
		{
			Uart0::write("  Periodic Timer ISRs (500 ms) : ");
			Uart0::write_u32(g_periodic_isr_count);
			Uart0::write_line("");
			Uart0::write("  One-Shot Boxcar Gates (10 us): ");
			Uart0::write_u32(g_oneshot_gate_count);
			Uart0::write_line("");
			Uart0::write("  BOOT Button Falling ISRs     : ");
			Uart0::write_u32(g_boot_falling_count);
			Uart0::write_line("");
			Uart0::write("  GPIO 2 = ");
			Uart0::write(Gpio<2>::read() ? "1" : "0");
			Uart0::write(" | GPIO 33 = ");
			Uart0::write_line(Gpio<33>::read() ? "1" : "0");
		}
		else if (cmd[0] != '\0')
		{
			Uart0::write("Unknown command: ");
			Uart0::write_line(cmd);
		}
	}
}

extern "C" [[noreturn]] void app_main()
{
	asm volatile(
		"movi a1, 0x3FFE0000\n"
		"movi a2, _bss_start\n"
		"movi a3, _bss_end\n"
		"movi a4, 0\n"
		"1:\n"
		"bgeu a2, a3, 2f\n"
		"s32i a4, a2, 0\n"
		"addi a2, a2, 4\n"
		"j 1b\n"
		"2:\n"
		"call0 main_loop\n"
	);
	__builtin_unreachable();
}
