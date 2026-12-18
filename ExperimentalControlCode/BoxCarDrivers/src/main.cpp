#include <cstdint>
#include "freestanding_mem.hpp"
#include "board_config.hpp"
#include "boxcar_scpi.hpp"
#include "interrupts.hpp"
#include "timer.hpp"
#include "uart.hpp"

using esp32::hal::Ads868xRange;
using esp32::hal::InterruptController;
using esp32::hal::PinInterrupt;
using esp32::hal::PinMode;
using esp32::hal::SpiMode;
using esp32::hal::Timer0_0;
using esp32::hal::TimerMode;
using esp32::hal::Uart0;

using board::ADC_VREF_MV;
using board::Adc1;
using board::Adc2;
using board::Boxcar;
using board::SharedAdcSpi;

namespace {

constexpr uintptr_t TIMG0_WDTCONFIG0     = 0x3FF5F048;
constexpr uintptr_t TIMG0_WDTWPROTECT    = 0x3FF5F064;
constexpr uintptr_t RTC_CNTL_WDTCONFIG0  = 0x3FF4808C;
constexpr uintptr_t RTC_CNTL_WDTWPROTECT = 0x3FF480A4;
constexpr uint32_t  WDT_WRITE_KEY        = 0x50D83AA1;

void disable_watchdogs()
{
	*reinterpret_cast<volatile uint32_t*>(TIMG0_WDTWPROTECT) = WDT_WRITE_KEY;
	*reinterpret_cast<volatile uint32_t*>(TIMG0_WDTCONFIG0)  = 0;

	*reinterpret_cast<volatile uint32_t*>(RTC_CNTL_WDTWPROTECT) = WDT_WRITE_KEY;
	*reinterpret_cast<volatile uint32_t*>(RTC_CNTL_WDTCONFIG0)  = 0;
}

} // namespace

extern "C" [[noreturn]] void main_loop()
{
	disable_watchdogs();

	Uart0::init<115200>();
	InterruptController::init();

	// Timer0_0: 1 MHz monotonic clock (used for microsecond delays)
	Timer0_0::init<40, TimerMode::Periodic>();
	Timer0_0::start();

	// Initialize shared VSPI bus and both ADS868x ADCs
	SharedAdcSpi::init<10'000'000, SpiMode::Mode0>();
	Adc1::init(ADC_VREF_MV);
	Adc2::init(ADC_VREF_MV);
	Adc1::set_range(Ads868xRange::Bipolar3Vref);
	Adc2::set_range(Ads868xRange::Bipolar3Vref);

	// Initialize Boxcar Controller (rising-edge external trigger on GPIO 4, gate on GPIO 2)
	Boxcar::init<PinInterrupt::RisingEdge, PinMode::InputPullDown>();

	char line[128];
	while (true)
	{
		Uart0::read_line(line, sizeof(line));
		if (line[0] != '\0')
		{
			app::scpi::process_line(line);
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
