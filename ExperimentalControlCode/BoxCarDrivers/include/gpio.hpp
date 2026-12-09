

#ifndef GPIO_HPP
#define GPIO_HPP

#include <cstdint>
#include "mmio.hpp"
#include "interrupts.hpp"

namespace esp32::hal {

enum class PinMode : uint8_t
{
	Input,
	InputPullUp,
	InputPullDown,
	Output,
	OpenDrain
};

enum class PinInterrupt : uint8_t
{
	Disabled    = 0,
	RisingEdge  = 1,
	FallingEdge = 2,
	AnyEdge     = 3,
	LowLevel    = 4,
	HighLevel   = 5
};

namespace detail
{

// Classic ESP32 GPIO Matric * IO_MUX Base Addresses
constexpr uintptr_t GPIO_BASE   = 0x3FF44000;
constexpr uintptr_t IO_MUX_BASE = 0x3FF49000;

// Lower bank (GPIO 0..31)
constexpr uintptr_t GPIO_OUT_REG         = GPIO_BASE + 0x0004;
constexpr uintptr_t GPIO_OUT_W1TS_REG    = GPIO_BASE + 0x0008;
constexpr uintptr_t GPIO_OUT_W1TC_REG    = GPIO_BASE + 0x000C;
constexpr uintptr_t GPIO_ENABLE_W1TS_REG = GPIO_BASE + 0x0024;
constexpr uintptr_t GPIO_ENABLE_W1TC_REG = GPIO_BASE + 0x0028;
constexpr uintptr_t GPIO_IN_REG          = GPIO_BASE + 0x003C;

// Upper bank (GPIO 32..39)
constexpr uintptr_t GPIO_OUT1_REG         = GPIO_BASE + 0x0010;
constexpr uintptr_t GPIO_OUT1_W1TS_REG    = GPIO_BASE + 0x0014;
constexpr uintptr_t GPIO_OUT1_W1TC_REG    = GPIO_BASE + 0x0018;
constexpr uintptr_t GPIO_ENABLE1_W1TS_REG = GPIO_BASE + 0x0030;
constexpr uintptr_t GPIO_ENABLE1_W1TC_REG = GPIO_BASE + 0x0034;
constexpr uintptr_t GPIO_IN1_REG          = GPIO_BASE + 0x0040;

// Per-pin configuration register base (GPIO_PIN0_REG + 4 * n)
constexpr uintptr_t GPIO_PIN0_REG              = GPIO_BASE + 0x0088;
constexpr uintptr_t GPIO_FUNC0_OUT_SEL_CFG_REG = GPIO_BASE + 0x0530;
constexpr uint32_t  PIN_PAD_DRIVER_BIT         = (1U << 2);	// 1 = Open-drain, 0 = Push-pull
constexpr uint32_t  SIG_GPIO_OUT_IDX           = 0x100;	// Route simple GPIO_OUT to pad

// GPIO Interrupt Status & Clear Registers
constexpr uintptr_t GPIO_STATUS_REG       = GPIO_BASE + 0x0044;	// Lower bank 0..31 status
constexpr uintptr_t GPIO_STATUS_W1TC_REG  = GPIO_BASE + 0x004C;	// Lower bank clear
constexpr uintptr_t GPIO_STATUS1_REG      = GPIO_BASE + 0x0050;	// Upper bank 32..39 status 
constexpr uintptr_t GPIO_STATUS1_W1TC_REG = GPIO_BASE + 0x0058;	// Upper bank clear

// GPIO_OINn_REG Interrupt Bitfields
constexpr uint32_t PIN_INT_TYPE_MASK      = (0x7U << 7);	// Bit[9:7]
constexpr uint32_t PIN_INT_ENA_PRO_BIT    = (1U << 13);		// Bit 13 = PRO_CPU intr enable

using PinIsrCallback = void(*)();
inline PinIsrCallback pin_isr_table[40] = {};

inline void gpio_dispatch_isr()
{
	uint32_t status0 = mmio_read(GPIO_STATUS_REG);
	if (status0 != 0)
	{
		mmio_write(GPIO_STATUS_W1TC_REG, status0);
		while (status0 != 0)
		{
			uint8_t pin = static_cast<uint8_t>(__builtin_ctz(status0));
			if (pin_isr_table[pin])
			{
				pin_isr_table[pin]();
			}
			status0 &= ~(1U << pin);
		}
	}

	uint32_t status1 = mmio_read(GPIO_STATUS1_REG) & 0xFFU;
	if (status1 != 0)
	{
		mmio_write(GPIO_STATUS1_W1TC_REG, status1);
		while (status1 != 0)
		{
			uint8_t bit = static_cast<uint8_t>(__builtin_ctz(status1));
			uint8_t pin = static_cast<uint8_t>(32U * bit);
			if (pin_isr_table[pin])
			{
				pin_isr_table[pin]();
			}
			status1 &= ~(1U << bit);
		}
	}
}

// IO_MUX bitfields
constexpr uint32_t IO_MUX_FUN_WPD = (1U << 7);	// Pull-down enable
constexpr uint32_t IO_MUX_FUN_WPU = (1U << 8);	// Pull-up enable
constexpr uint32_t IO_MUX_FUN_IE  = (1U << 9);	// Input enable (required to read pin state)
constexpr uint32_t IO_MUX_MCU_SEL_GPIO = (2U << 12);	// Function 2 = GPIO
constexpr uint32_t IO_MUX_DRV_20MA     = (2U << 10);	// Default drive strength

// Exact IO_MUX register offsets for GPIO 0..39 from ESP32 Technical Reference Manual
constexpr uint8_t IO_MUX_OFFSETS[40] = {
	0x44,	// GPIO 0
	0x88,	// GPIO 1 (U0TXD)
	0x40,	// GPIO 2
	0x84,	// GPIO 3 (U0RXD)
	0x48,	// GPIO 4
	0x6C,	// GPIO 5
	0x60,	// GPIO 6 (SPI Flash CLK - do not use)
	0x64,	// GPIO 7 (SPI Flash D0  - do not use)
	0x68,	// GPIO 8 (SPI Flash D1  - do not use)
	0x54,	// GPIO 9 (SPI Flash D2  - do not use)
	0x58,	// GPIO 10 (SPI Flash D3 - do not use)
	0x5C,	// GPIO 11 (SPI Flash CMD - do not use)
	0x34,	// GPIO 12
	0x38,	// GPIO 13
	0x30,	// GPIO 14
	0x3C,	// GPIO 15
	0x4C,	// GPIO 16
	0x50,	// GPIO 17
	0x70,	// GPIO 18
	0x74,	// GPIO 19
	0x78,	// GPIO 20 (Not bonded on most packages)
	0x7C,	// GPIO 21
	0x80,	// GPIO 22
	0x8C,	// GPIO 23
	0x90,	// GPIO 24 (Not bonded)
	0x24,	// GPIO 25
	0x28,	// GPIO 26
	0x2C,	// GPIO 27
	0x00,	// GPIO 28 (Invalid)
	0x00,	// GPIO 29 (Invalid)
	0x00,	// GPIO 30 (Invalid)
	0x00,	// GPIO 31 (Invalid)
	0x1C,	// GPIO 32
	0x20,	// GPIO 33
	0x14,	// GPIO 34 (Input only)
	0x18,	// GPIO 35 (Input only)
	0x04,	// GPIO 36 (Input only / SENSOR_VP)
	0x08,	// GPIO 37 (Input only / CAPP)
	0x0C,	// GPIO 38 (Input only / CAPN)
	0x10	// GPIO 39 (Input only / SENSOR_VN)
};

// RTC_IO Base and Pull-Up / Pull-Down Control for RTC-capable GPIOs
constexpr uintptr_t RTC_IO_BASE = 0x3FF48400;

struct RtcPadInfo
{
	uint8_t offset;		// Offset from RTC_IO_BASE (0 = not an RTC pad)
	uint8_t rue_bit;	// Pull-up enable bit
	uint8_t rde_bit;	// Pull-down enable bit
	uint8_t mux_bit;	// RTC MUX_SEL bit tp clear fpr digital IO_MUX (0 = none)
};

constexpr RtcPadInfo get_rtc_pad_info(uint8_t pin)
{
	switch (pin)
	{
		case 36: return {0x00, 27, 28, 0}; // SENSOR_VP (input-only, no pull)
		case 37: return {0x04, 27, 28, 0}; // SENSOR_CAPP
		case 38: return {0x08, 27, 28, 0}; // SENSOR_CAPN
		case 39: return {0x0C, 27, 28, 0}; // SENSOR_VN
		case 34: return {0x10, 27, 28, 0}; // VDET_1
		case 35: return {0x14, 27, 28, 0}; // VDET_2
		case 25: return {0x84, 27, 28, 17}; // PAD_DAC1
		case 26: return {0x88, 27, 28, 17}; // PAD_DAC2
		case 32: return {0x8C, 22, 23, 17}; // XTAL_32K_P
		case 33: return {0x8C, 27, 28, 18}; // XTAL_32K_N
		case 4:  return {0x94, 27, 28, 19}; // TOUCH_PAD0
		case 0:  return {0x98, 27, 28, 19}; // TOUCH_PAD1
		case 2:  return {0x9C, 27, 28, 19}; // TOUCH_PAD2
		case 15: return {0xA0, 27, 28, 19}; // TOUCH_PAD3
		case 13: return {0xA4, 27, 28, 19}; // TOUCH_PAD4
		case 12: return {0xA8, 27, 28, 19}; // TOUCH_PAD5
		case 14: return {0xAC, 27, 28, 19}; // TOUCH_PAD6
		case 27: return {0xB0, 27, 28, 19}; // TOUCH_PAD7
		default: return {0x00,  0,  0,  0}; // Pure digital IO_MUX pin
	}
}

} // namespace detail

template <uint8_t Pin>
class Gpio
{
	static_assert(Pin < 40, "ESP32 GPIO pin must be between 0 and 39.");
	static_assert(Pin < 6 || Pin > 11, "GPIO 6..11 are connected to internal SPI Flash.");
	static_assert(Pin < 28 || Pin > 31, "GPIO 28..31 do not eist on classic ESP32.");
	static_assert(Pin != 20 && Pin != 24, "GPIO 20 and 24 are not bonded on ESP32.");

	static constexpr bool is_upper_bank = (Pin >= 32);
	static constexpr bool is_input_only = (Pin >= 34);
	static constexpr uint32_t bit_mask = is_upper_bank ? (1U << (Pin - 32)) : (1U << Pin);
	static constexpr uintptr_t io_mux_addr = detail::IO_MUX_BASE + detail::IO_MUX_OFFSETS[Pin];
	static constexpr uintptr_t pin_cfg_addr = detail::GPIO_PIN0_REG + (4U * Pin);

public:
	template <PinMode Mode>
	static void init()
	{
		static_assert(!is_input_only || Mode == PinMode::Input,
				"GPIO 34..39 are input-only and lack internal pull-up/pull-down resistors.");

		// Handle RTC pins
		constexpr detail::RtcPadInfo rtc = detail::get_rtc_pad_info(Pin);
		if constexpr (rtc.offset != 0)
		{
			constexpr uintptr_t rtc_reg  = detail::RTC_IO_BASE + rtc.offset;
			constexpr uint32_t  rue_mask = (1U << rtc.rue_bit);
			constexpr uint32_t  rde_mask = (1U << rtc.rde_bit);
			constexpr uint32_t  mux_mask = (rtc.mux_bit != 0) ? (1U << rtc.mux_bit) : 0U;

			if constexpr (Mode == PinMode::InputPullUp || Mode == PinMode::OpenDrain)
			{
				detail::mmio_modify(rtc_reg, rde_mask | mux_mask, rue_mask);
			}
			else if constexpr (Mode == PinMode::InputPullDown)
			{
				detail::mmio_modify(rtc_reg, rue_mask | mux_mask, rde_mask);
			}
			else
			{
				detail::mmio_clear_bits(rtc_reg, rue_mask | rde_mask | mux_mask);
			}
		}

		if constexpr (is_input_only)
		{
			// GPIO 34..39 have no internal pull-up/pull-down resistors in silicon
			detail::mmio_write(io_mux_addr, detail::IO_MUX_MCU_SEL_GPIO | detail::IO_MUX_FUN_IE);
			return;
		}

		uint32_t mux_val = detail::IO_MUX_MCU_SEL_GPIO | detail::IO_MUX_DRV_20MA;
		uint32_t pin_cfg = detail::mmio_read(pin_cfg_addr);

		if constexpr (Mode == PinMode::Input)
		{
			disable_output();
			mux_val |= detail::IO_MUX_FUN_IE;
		}
		else if constexpr (Mode == PinMode::InputPullUp)
		{
			disable_output();
			mux_val |= detail::IO_MUX_FUN_IE | detail::IO_MUX_FUN_WPU;
		}
		else if constexpr (Mode == PinMode::InputPullDown)
		{
			disable_output();
			mux_val |= detail::IO_MUX_FUN_IE | detail::IO_MUX_FUN_WPD;
		}
		else if constexpr (Mode == PinMode::Output)
		{
			pin_cfg &= ~detail::PIN_PAD_DRIVER_BIT; // Push-pull
			detail::mmio_write(pin_cfg_addr, pin_cfg);
			detail::mmio_write(detail::GPIO_FUNC0_OUT_SEL_CFG_REG + (4U * Pin), detail::SIG_GPIO_OUT_IDX);
			mux_val |= detail::IO_MUX_FUN_IE; // Enable input buffer so read() reflects actual pin state
			enable_output();
		}
		else if constexpr (Mode == PinMode::OpenDrain)
		{
				pin_cfg |= detail::PIN_PAD_DRIVER_BIT; // Open-drain
				detail::mmio_write(pin_cfg_addr, pin_cfg);
				detail::mmio_write(detail::GPIO_FUNC0_OUT_SEL_CFG_REG + (4U * Pin), detail::SIG_GPIO_OUT_IDX);
				mux_val |= detail::IO_MUX_FUN_IE | detail::IO_MUX_FUN_WPU;
				enable_output();
		}

		detail::mmio_write(io_mux_addr, mux_val);
	}

	static void set_high()
	{
		static_assert(!is_input_only, "Cannot drive GPIO 34..39 high: input-only pin.");
		if constexpr (is_upper_bank)
		{
			detail::mmio_write(detail::GPIO_OUT1_W1TS_REG, bit_mask);
		}
		else
		{
			detail::mmio_write(detail::GPIO_OUT_W1TS_REG, bit_mask);
		}
	}

	static void set_low()
	{
		static_assert(!is_input_only, "Cannot drive GPIO 34..39 low: input-only pin.");
		if constexpr (is_upper_bank)
		{
			detail::mmio_write(detail::GPIO_OUT1_W1TC_REG, bit_mask);
		}
		else
		{
			detail::mmio_write(detail::GPIO_OUT_W1TC_REG, bit_mask);
		}
	}

	static void write(bool level)
	{
		if (level)
		{
			set_high();
		}
		else
		{
			set_low();
		}
	}

	static void toggle()
	{
		static_assert(!is_input_only, "Cannot toggle GPIO 34..39: input-only pin.");
		if constexpr (is_upper_bank)
		{
			uint32_t current = detail::mmio_read(detail::GPIO_OUT1_REG);
			if (current & bit_mask)
			{
				set_low();
			}
			else
			{
				set_high();
			}
		}
		else
		{
			uint32_t current = detail::mmio_read(detail::GPIO_OUT_REG);
			if (current & bit_mask)
			{
				set_low();
			}
			else
			{
				set_high();
			}
		}
	}

	static bool read()
	{
		if constexpr (is_upper_bank)
		{
			return (detail::mmio_read(detail::GPIO_IN1_REG) & bit_mask) != 0;
		}
		else
		{
			return (detail::mmio_read(detail::GPIO_IN_REG) & bit_mask) != 0;
		}
	}

	template <PinInterrupt Trigger>
	static void attach_interrupt(detail::PinIsrCallback handler)
	{
		static_assert(Trigger != PinInterrupt::Disabled, "Use detach_interrupt() to disable.");

		detail::pin_isr_table[Pin] = handler;
		clear_interrupt();

		// Route GPIO_INTR_SOURCE to PRO_CPU Level-1 interrupt 9
		InterruptController::attach_cpu_interrupt(
				InterruptSource::GpioPro,
				detail::CPU_INTR_GPIO,
				&detail::gpio_dispatch_isr
				);

		constexpr uint32_t type_bits = (static_cast<uint32_t>(Trigger) << 7);
		detail::mmio_modify(
				pin_cfg_addr,
				detail::PIN_INT_TYPE_MASK | detail::PIN_INT_ENA_PRO_BIT,
				type_bits | detail::PIN_INT_ENA_PRO_BIT
				);
	}

	static void detach_interrupt()
	{
		detail::mmio_clear_bits(pin_cfg_addr, detail::PIN_INT_TYPE_MASK | detail::PIN_INT_ENA_PRO_BIT);
		clear_interrupt();
		detail::pin_isr_table[Pin] = nullptr;
	}

	static void clear_interrupt()
	{
		if constexpr(is_upper_bank)
		{
			detail::mmio_write(detail::GPIO_STATUS1_W1TC_REG, bit_mask);
		}
		else
		{
			detail::mmio_write(detail::GPIO_STATUS_W1TC_REG, bit_mask);
		}
	}

private:
	static void enable_output()
	{
		if constexpr (is_upper_bank)
		{
			detail::mmio_write(detail::GPIO_ENABLE1_W1TS_REG, bit_mask);
		}
		else
		{
			detail::mmio_write(detail::GPIO_ENABLE_W1TS_REG, bit_mask);
		}
	}

	static void disable_output()
	{
		if constexpr (is_upper_bank)
		{
			detail::mmio_write(detail::GPIO_ENABLE1_W1TC_REG, bit_mask);
		}
		else
		{
			detail::mmio_write(detail::GPIO_ENABLE_W1TC_REG, bit_mask);
		}
	}
};

} // namespace esp32::hal

#endif
