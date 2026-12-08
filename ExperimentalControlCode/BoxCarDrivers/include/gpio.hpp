

#ifndef GPIO_HPP
#define GPIO_HPP

#include <cstdint>

namespace esp32::hal {

enum class PinMode : uint8_t
{
	Input,
	InputPullUp,
	InputPullDown,
	Output,
	OpenDrain
};

namespace detail
{

// Classic ESP32 GPIO Matric * IO_MUX Base Adresses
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
constexpr uintptr_t GPIO_PIN0_REG = GPIO_BASE + 0x0088;
constexpr uint32_t  PIN_PAD_DRIVER_BIT = (1U << 2);	// 1 = Open-drain, 0 = Push-pill

// IO_MUX bitfields
constexpr uint32_t IO_MUX_FUN_WPD = (1U << 7);	// Pull-down enable
constexpr uint32_t IO_MUX_FUN_WPU = (1U << 8);	// Pull-up enable
constexpr uint32_t IO_MUX_FUN_IE  = (1U << 9);	// Input enable (required to read pin state)
constexpr uint32_t IO_MUX_MCU_SEL_GPIO = (2U << 12);	// Finction 2 = GPIO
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

inline void mmio_write(uintptr_t addr, uint32_t val)
{
	*reinterpret_cast<volatile uint32_t*>(addr) = val;
}

inline uint32_t mmio_read(uintptr_t addr)
{
	return *reinterpret_cast<volatile uint32_t*>(addr);
}

} // namespace detail

template <uint8_t Pin>
class Gpio
{
	static_assert(Pin < 40, "ESP32 GPIO pin must be between 0 and 39.");
	static_assert(Pin < 6 || Pin > 11, "GPIO 6..11 are connected to internal SPI Flash.");
	static_assert(Pin < 28 || Pin > 31, "GPIO 28..31 do no eist on classic ESP32.");
	static_assert(Pin != 20 && Pin != 24, "GPIO 20 and 24 are not bonded on ESP32.");

	static constexpr bool is_upper_bank = (Pin >= 32);
	static constexpr bool is_input_only = (Pin >= 34);
	static constexpr uint32_t bit_mask = is_upper_bank ? (1U << (Pin - 32)) : (1U << Pin);
	static constexpr uintptr_t io_mux_addr = detail::IO_MIX_BASE + detail::IO_MUX_OFFSET[Pin];
	static constexpr uintptr_t pin_cfg_addr = detail::GPIO_PIN0_REG + (4U * Pin);

public:
	static void init(PinMode mode)
	{
		if constexpr (is_input_only)
		{
			static_assert(true, "GPIO 34..39 only support PinMode::Input.");
			// GPIO 34..39 have no internal pull-up/pull-down resistors in silicon
			detail::mmio_write(
