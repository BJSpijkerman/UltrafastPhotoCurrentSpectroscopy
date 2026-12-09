#include <cstdint>
#include "freestanding_mem.hpp"
#include "gpio.hpp"
#include "interrupts.hpp"
#include "uart.hpp"

using esp32::hal::Gpio;
using esp32::hal::InterruptController;
using esp32::hal::PinInterrupt;
using esp32::hal::PinMode;
using esp32::hal::Uart0;

namespace {

constexpr uintptr_t TIMG0_WDTCONFIG0     = 0x3FF5F048;
constexpr uintptr_t TIMG0_WDTWPROTECT    = 0x3FF5F064;
constexpr uintptr_t RTC_CNTL_WDTCONFIG0  = 0x3FF4808C;
constexpr uintptr_t RTC_CNTL_WDTWPROTECT = 0x3FF480A4;
constexpr uint32_t  WDT_WRITE_KEY        = 0x50D83AA1;

// Shared state modified inside hardware ISRs
volatile uint32_t g_boot_falling_count = 0;
volatile uint32_t g_gpio34_rising_count = 0;
volatile bool     g_boot_event_flag = false;

void disable_watchdogs()
{
	*reinterpret_cast<volatile uint32_t*>(TIMG0_WDTWPROTECT) = WDT_WRITE_KEY;
	*reinterpret_cast<volatile uint32_t*>(TIMG0_WDTCONFIG0)  = 0;

	*reinterpret_cast<volatile uint32_t*>(RTC_CNTL_WDTWPROTECT) = WDT_WRITE_KEY;
	*reinterpret_cast<volatile uint32_t*>(RTC_CNTL_WDTCONFIG0)  = 0;
}

void short_delay()
{
	for (volatile uint32_t i = 0; i < 10000; ++i)
	{
		asm volatile("nop");
	}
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

// ISR 1: Fires on falling edge of onboard BOOT button (GPIO 0)
void on_boot_falling_edge()
{
	g_boot_falling_count = g_boot_falling_count + 1;
	g_boot_event_flag = true;
	Gpio<2>::toggle();
}

// ISR 2: Fires on rising edge of upper-bank input pin (GPIO 34)
void on_gpio34_rising_edge()
{
	g_gpio34_rising_count = g_gpio34_rising_count + 1;
}

void run_self_tests()
{
	Uart0::write_line("\n--- Running Bare-Metal HAL Self-Tests ---");

	// 1. Lower-bank RTC pull-up / pull-down test (GPIO 4)
	Gpio<4>::init<PinMode::InputPullUp>();
	short_delay();
	bool gpio4_pu = Gpio<4>::read();

	Gpio<4>::init<PinMode::InputPullDown>();
	short_delay();
	bool gpio4_pd = Gpio<4>::read();
	print_result("GPIO 4 (Lower Bank) Pull-Up=1 & Pull-Down=0", gpio4_pu && !gpio4_pd);

	// 2. Upper-bank RTC pull-up / pull-down test (GPIO 32)
	Gpio<32>::init<PinMode::InputPullUp>();
	short_delay();
	bool gpio32_pu = Gpio<32>::read();

	Gpio<32>::init<PinMode::InputPullDown>();
	short_delay();
	bool gpio32_pd = Gpio<32>::read();
	print_result("GPIO 32 (Upper Bank) Pull-Up=1 & Pull-Down=0", gpio32_pu && !gpio32_pd);

	// 3. Lower-bank push-pull output & readback (GPIO 2)
	Gpio<2>::init<PinMode::Output>();
	Gpio<2>::set_high();
	short_delay();
	bool gpio2_hi = Gpio<2>::read();

	Gpio<2>::set_low();
	short_delay();
	bool gpio2_lo = Gpio<2>::read();
	print_result("GPIO 2 (Lower Bank) Output High/Low Readback", gpio2_hi && !gpio2_lo);

	// 4. Upper-bank push-pull output & toggle readback (GPIO 33)
	Gpio<33>::init<PinMode::Output>();
	Gpio<33>::set_high();
	short_delay();
	bool gpio33_hi = Gpio<33>::read();

	Gpio<33>::toggle();
	short_delay();
	bool gpio33_lo = Gpio<33>::read();
	print_result("GPIO 33 (Upper Bank) Output & Toggle Readback", gpio33_hi && !gpio33_lo);

	// 5. Verify Xtensa VECBASE points to our aligned vector table at 0x40080000
	uintptr_t vecbase = 0;
	asm volatile("rsr.vecbase %0" : "=a"(vecbase));
	print_result("Xtensa VECBASE Installed at 0x40080000", vecbase == 0x40080000U);

	Uart0::write_line("--- Self-Tests Complete ---\n");
}

} // namespace

extern "C" [[noreturn]] void main_loop()
{
	disable_watchdogs();

	// Initialize UART0 and Xtensa Level-1 Interrupt Controller
	Uart0::init<115200>();
	InterruptController::init();

	Uart0::write_line("\n==============================================");
	Uart0::write_line("ESP32-DevKitC Bare-Metal HAL & ISR Console");
	Uart0::write("UART0 Baud: ");
	Uart0::write_u32(115200);
	Uart0::write(" | Test Hex: ");
	Uart0::write_hex(0xDEADBEEF);
	Uart0::write_line("");
	Uart0::write_line("==============================================");

	run_self_tests();

	// Attach hardware edge interrupts on lower bank (GPIO 0) and upper bank (GPIO 34)
	Gpio<0>::init<PinMode::InputPullUp>();
	Gpio<0>::attach_interrupt<PinInterrupt::FallingEdge>(&on_boot_falling_edge);

	Gpio<34>::init<PinMode::Input>();
	Gpio<34>::attach_interrupt<PinInterrupt::RisingEdge>(&on_gpio34_rising_edge);

	Uart0::write_line("Hardware Interrupts Active:");
	Uart0::write_line("  - GPIO 0  (BOOT button): FallingEdge -> Toggles GPIO 2 & increments counter");
	Uart0::write_line("  - GPIO 34 (Upper bank) : RisingEdge  -> Increments counter (jumper GPIO 33 -> 34)");
	Uart0::write_line("");
	Uart0::write_line("Commands:");
	Uart0::write_line("  test   - Re-run GPIO & VECBASE self-tests");
	Uart0::write_line("  high   - Set GPIO 2 & GPIO 33 HIGH");
	Uart0::write_line("  low    - Set GPIO 2 & GPIO 33 LOW");
	Uart0::write_line("  toggle - Toggle GPIO 2 & GPIO 33");
	Uart0::write_line("  pulse  - Pulse GPIO 33 LOW->HIGH->LOW (triggers GPIO 34 ISR if jumpered)");
	Uart0::write_line("  read   - Read pin states and hardware ISR counters");
	Uart0::write_line("  reset  - Reset ISR counters to 0");

	char cmd[64];
	while (true)
	{
		Uart0::write("\nesp32> ");
		Uart0::read_line(cmd, sizeof(cmd));

		if (str_eq(cmd, "test"))
		{
			run_self_tests();
		}
		else if (str_eq(cmd, "high"))
		{
			Gpio<2>::set_high();
			Gpio<33>::set_high();
			Uart0::write_line("GPIO 2 & GPIO 33 -> HIGH");
		}
		else if (str_eq(cmd, "low"))
		{
			Gpio<2>::set_low();
			Gpio<33>::set_low();
			Uart0::write_line("GPIO 2 & GPIO 33 -> LOW");
		}
		else if (str_eq(cmd, "toggle"))
		{
			Gpio<2>::toggle();
			Gpio<33>::toggle();
			Uart0::write("GPIO 2 -> ");
			Uart0::write(Gpio<2>::read() ? "HIGH" : "LOW");
			Uart0::write(" | GPIO 33 -> ");
			Uart0::write_line(Gpio<33>::read() ? "HIGH" : "LOW");
		}
		else if (str_eq(cmd, "pulse"))
		{
			Gpio<33>::set_low();
			short_delay();
			Gpio<33>::set_high();
			short_delay();
			Gpio<33>::set_low();
			Uart0::write("Pulsed GPIO 33. GPIO 34 Rising ISR count = ");
			Uart0::write_u32(g_gpio34_rising_count);
			Uart0::write_line("");
		}
		else if (str_eq(cmd, "read"))
		{
			Uart0::write("  GPIO 0  (BOOT)   : ");
			Uart0::write_line(Gpio<0>::read() ? "1 (Released)" : "0 (Pressed)");
			Uart0::write("  GPIO 2  (OUT)    : ");
			Uart0::write_line(Gpio<2>::read() ? "1" : "0");
			Uart0::write("  GPIO 33 (OUT)    : ");
			Uart0::write_line(Gpio<33>::read() ? "1" : "0");
			Uart0::write("  GPIO 34 (IN)     : ");
			Uart0::write_line(Gpio<34>::read() ? "1" : "0");
			Uart0::write("  ISR GPIO 0  Fall : ");
			Uart0::write_u32(g_boot_falling_count);
			Uart0::write_line("");
			Uart0::write("  ISR GPIO 34 Rise : ");
			Uart0::write_u32(g_gpio34_rising_count);
			Uart0::write_line("");
		}
		else if (str_eq(cmd, "reset"))
		{
			g_boot_falling_count = 0;
			g_gpio34_rising_count = 0;
			g_boot_event_flag = false;
			Uart0::write_line("ISR counters reset to 0.");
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
		"call0 main_loop\n"
	);
	__builtin_unreachable();
}
