#ifndef SPI_HPP
#define SPI_HPP

#include <cstddef>
#include <cstdint>
#include "mmio.hpp"
#include "gpio.hpp"

namespace esp32::hal {

enum class SpiBus : uint8_t
{
	Spi2 = 2,	// HSPI (0x3FF64000)
	Spi3 = 3	// VSPI (0x3FF65000)
};

enum class SpiMode : uint8_t
{
	Mode0 = 0,	// CPOL = 0, CPHA = 0 (Idle Low, Sample Rising)
	Mode1 = 1,	// CPOL = 0, CPHA = 1 (Idle Low, Sample Falling)
	Mode2 = 2,	// CPOL = 1, CPHA = 0 (Idle High, Sample Falling)
	Mode3 = 3	// CPOL = 1, CPHA = 1 (Idle High, Sample Rising)
};

namespace detail
{

// SPI Peripheral Base Addresses
constexpr uintptr_t SPI2_BASE = 0x3FF64000;
constexpr uintptr_t SPI3_BASE = 0x3FF65000;

// DPORT Peripheral Clock & Reset Registers
constexpr uintptr_t DPORT_PERIP_CLK_EN_REG = 0x3FF000C0;
constexpr uintptr_t DPORT_PERIP_RST_EN_REG = 0x3FF000C4;
constexpr uint32_t  DPORT_SPI2_CLK_BIT     = (1U << 6);		// SPI2 (HSPI)
constexpr uint32_t  DPORT_SPI3_CLK_BIT     = (1U << 16);	// SPI3 (VSPI)

// SPI Register Offsets (relative to SPI2_BASE or SPI3_BASE)
constexpr uintptr_t SPI_CMD_OFFSET         = 0x0000;
constexpr uintptr_t SPI_ADDR_OFFSET        = 0x0004;
constexpr uintptr_t SPI_CTRL_OFFSET        = 0x0008;
constexpr uintptr_t SPI_CTRL1_OFFSET       = 0x000C;
constexpr uintptr_t SPI_RD_STATUS_OFFSET   = 0x0010;
constexpr uintptr_t SPI_CTRL2_OFFSET       = 0x0014;
constexpr uintptr_t SPI_CLOCK_OFFSET       = 0x0018;
constexpr uintptr_t SPI_USER_OFFSET        = 0x001C;
constexpr uintptr_t SPI_USER1_OFFSET       = 0x0020;
constexpr uintptr_t SPI_USER2_OFFSET       = 0x0024;
constexpr uintptr_t SPI_MOSI_DLEN_OFFSET   = 0x0028;
constexpr uintptr_t SPI_MISO_DLEN_OFFSET   = 0x002C;
constexpr uintptr_t SPI_SLV_WR_ST_OFFSET   = 0x0030;
constexpr uintptr_t SPI_PIN_OFFSET         = 0x0034;
constexpr uintptr_t SPI_SLAVE_OFFSET       = 0x0038;
constexpr uintptr_t SPI_W0_OFFSET          = 0x0080;	// W0..W15 (16 x 32-bit words = 64 bytes)

// SPI_CMD_REG bits
constexpr uint32_t SPI_USR_BIT             = (1U << 18);	// Start user-defined SPI transaction

// SPI_CLOCK_REG bits
constexpr uint32_t SPI_CLK_EQU_SYSCLK      = (1U << 31);	// 1 = bypass prescaler (APB_CLK)
constexpr uint32_t SPI_CLKDIV_PRE_SHIFT    = 18;
constexpr uint32_t SPI_CLKCNT_N_SHIFT      = 12;
constexpr uint32_t SPI_CLKCNT_H_SHIFT      = 6;
constexpr uint32_t SPI_CLKCNT_L_SHIFT      = 0;

// SPI_USER_REG bits
constexpr uint32_t SPI_DOUTDIN             = (1U << 0);		// Full-duplex simultaneous TX/RX
constexpr uint32_t SPI_CS_HOLD             = (1U << 5);		// Keep CS active after data phase
constexpr uint32_t SPI_CS_SETUP            = (1U << 4);		// Setup time before first clock edge
constexpr uint32_t SPI_CK_OUT_EDGE         = (1U << 7);		// Output clock phase (CPHA)
constexpr uint32_t SPI_USR_MISO            = (1U << 28);	// Enable MISO data phase
constexpr uint32_t SPI_USR_MOSI            = (1U << 27);	// Enable MOSI data phase

// SPI_PIN_REG bits
constexpr uint32_t SPI_CS1_DIS             = (1U << 1);
constexpr uint32_t SPI_CS2_DIS             = (1U << 2);
constexpr uint32_t SPI_CK_IDLE_EDGE        = (1U << 29);	// Clock idle polarity (CPOL)

// GPIO Matrix Input / Output Signal Indices
constexpr uintptr_t GPIO_FUNC0_IN_SEL_CFG_REG = GPIO_BASE + 0x0130;
constexpr uint32_t  GPIO_SIG_IN_SEL_BIT       = (1U << 7);	// Route input signal through GPIO Matrix

constexpr uint8_t SPI2_CLK_OUT_IDX  = 8;
constexpr uint8_t SPI2_MOSI_OUT_IDX = 9;
constexpr uint8_t SPI2_MISO_IN_IDX  = 9;
constexpr uint8_t SPI2_CS0_OUT_IDX  = 11;

constexpr uint8_t SPI3_CLK_OUT_IDX  = 63;
constexpr uint8_t SPI3_MOSI_OUT_IDX = 64;
constexpr uint8_t SPI3_MISO_IN_IDX  = 64;
constexpr uint8_t SPI3_CS0_OUT_IDX  = 65;

// Current APB_CLK frequency (40 MHz crystal)
constexpr uint32_t SPI_APB_CLK_HZ   = 40'000'000U;

} // namespace detail

template <SpiBus Bus, uint8_t SclkPin, uint8_t MosiPin, uint8_t MisoPin, uint8_t CsPin, uint8_t UseHwCs = true>
class SpiMaster
{
	static_assert(Bus == SpiBus::Spi2 || Bus == SpiBus::Spi3,
			"Only Spi2 (HSPI) and Spi3 (VSPI) are available for user peripherals.");
	static_assert(SclkPin < 34 && MosiPin < 34 && CsPin < 34,
			"SCLK, MOSI, and CS pins must be output-capable (GPIO 0..33).");
	static_assert(MisoPin < 40, "MISO pin must be valid GPIO 0..39.");

	static constexpr uintptr_t base          = (Bus == SpiBus::Spi2) ? detail::SPI2_BASE : detail::SPI3_BASE;
	static constexpr uintptr_t cmd_reg       = base + detail::SPI_CMD_OFFSET;
	static constexpr uintptr_t ctrl_reg      = base + detail::SPI_CTRL_OFFSET;
	static constexpr uintptr_t ctrl2_reg     = base + detail::SPI_CTRL2_OFFSET;
	static constexpr uintptr_t clock_reg     = base + detail::SPI_CLOCK_OFFSET;
	static constexpr uintptr_t user_reg      = base + detail::SPI_USER_OFFSET;
	static constexpr uintptr_t user1_reg     = base + detail::SPI_USER1_OFFSET;
	static constexpr uintptr_t user2_reg     = base + detail::SPI_USER2_OFFSET;
	static constexpr uintptr_t mosi_dlen_reg = base + detail::SPI_MOSI_DLEN_OFFSET;
	static constexpr uintptr_t miso_dlen_reg = base + detail::SPI_MISO_DLEN_OFFSET;
	static constexpr uintptr_t pin_reg       = base + detail::SPI_PIN_OFFSET;
	static constexpr uintptr_t slave_reg     = base + detail::SPI_SLAVE_OFFSET;
	static constexpr uintptr_t w0_reg        = base + detail::SPI_W0_OFFSET;

	static constexpr uint32_t clk_en_bit     = (Bus == SpiBus::Spi2)
		? detail::DPORT_SPI2_CLK_BIT
		: detail::DPORT_SPI3_CLK_BIT;

	static constexpr uint8_t clk_out_idx     = (Bus == SpiBus::Spi2) ? detail::SPI2_CLK_OUT_IDX  : detail::SPI3_CLK_OUT_IDX;
	static constexpr uint8_t mosi_out_idx    = (Bus == SpiBus::Spi2) ? detail::SPI2_MOSI_OUT_IDX : detail::SPI3_MOSI_OUT_IDX;
	static constexpr uint8_t miso_in_idx     = (Bus == SpiBus::Spi2) ? detail::SPI2_MISO_IN_IDX  : detail::SPI3_MISO_IN_IDX;
	static constexpr uint8_t cs0_out_idx     = (Bus == SpiBus::Spi2) ? detail::SPI2_CS0_OUT_IDX  : detail::SPI3_CS0_OUT_IDX;

public:
	// Initialize SPI Master peripheral, route pins via GPIO Matrix, and set clock + SPI mode.
	// At 40 MHz APB_CLK: ClockHz = 1'000'000 -> 1 MHz, 10'000'000 -> 10 MHz, 20'000'000 -> 20 MHz.
	template <uint32_t ClockHz = 1'000'000, SpiMode Mode = SpiMode::Mode0>
	static void init()
	{
		static_assert(ClockHz > 0 && ClockHz <= detail::SPI_APB_CLK_HZ,
				"SPI clock must be between 1 Hz and 40 MHz.");

// 1. Enable SPI2/SPI3 peripheral clock and release reset in DPORT
		detail::mmio_set_bits(detail::DPORT_PERIP_CLK_EN_REG, clk_en_bit);
		detail::mmio_clear_bits(detail::DPORT_PERIP_RST_EN_REG, clk_en_bit);

		// 2. Configure GPIO pins and attach to SPI signals via GPIO Matrix
		Gpio<SclkPin>::template init<PinMode::Output>();
		Gpio<MosiPin>::template init<PinMode::Output>();
		Gpio<MisoPin>::template init<PinMode::Input>();

		detail::mmio_write(detail::GPIO_FUNC0_OUT_SEL_CFG_REG + (4U * SclkPin), clk_out_idx);
		detail::mmio_write(detail::GPIO_FUNC0_OUT_SEL_CFG_REG + (4U * MosiPin), mosi_out_idx);
		detail::mmio_write(detail::GPIO_FUNC0_IN_SEL_CFG_REG  + (4U * miso_in_idx),
				detail::GPIO_SIG_IN_SEL_BIT | (MisoPin & 0x3FU));

		if constexpr (UseHwCs)
		{
			Gpio<CsPin>::template init<PinMode::Output>();
			detail::mmio_write(detail::GPIO_FUNC0_OUT_SEL_CFG_REG + (4U * CsPin), cs0_out_idx);
		}

		// 3. Configure Master mode, MSB-first bit order, and clean control registers
		detail::mmio_write(slave_reg, 0);	// Master mode (bit 30 = 0)
		detail::mmio_write(ctrl_reg, 0);	// MSB-first TX and RX
		detail::mmio_write(ctrl2_reg, 0);
		detail::mmio_write(user1_reg, 0);
		detail::mmio_write(user2_reg, 0);

		// 4. Configure SPI Clock Polarity (CPOL) and Phase (CPHA)
		constexpr bool cpol = (Mode == SpiMode::Mode2 || Mode == SpiMode::Mode3);
		constexpr bool cpha = (Mode == SpiMode::Mode1 || Mode == SpiMode::Mode3);

		uint32_t pin_val = detail::SPI_CS1_DIS | detail::SPI_CS2_DIS;
		if constexpr (cpol)
		{
			pin_val |= detail::SPI_CK_IDLE_EDGE;
		}
		detail::mmio_write(pin_reg, pin_val);

		uint32_t user_val = detail::SPI_DOUTDIN | detail::SPI_CS_SETUP | detail::SPI_CS_HOLD
		                  | detail::SPI_USR_MOSI | detail::SPI_USR_MISO;
		if constexpr (cpha)
		{
			user_val |= detail::SPI_CK_OUT_EDGE;
		}
		detail::mmio_write(user_reg, user_val);

		// 5. Configure SPI Clock Divider from 40 MHz APB_CLK
		set_clock<ClockHz>();
	}

	template <uint32_t ClockHz>
	static void set_clock()
	{
		if constexpr (ClockHz >= detail::SPI_APB_CLK_HZ)
		{
			detail::mmio_write(clock_reg, detail::SPI_CLK_EQU_SYSCLK);
		}
		else
		{
			// Find integer divider N = APB_CLK / ClockHz (clamped to 2..64 for single-stage prescaler)
			constexpr uint32_t total_div = (detail::SPI_APB_CLK_HZ + (ClockHz / 2U)) / ClockHz;
			constexpr uint32_t pre = (total_div > 64U) ? ((total_div + 63U) / 64U) : 1U;
			constexpr uint32_t n   = (total_div / pre) < 2U ? 2U : (total_div / pre);
			constexpr uint32_t h   = (n / 2U) - 1U;
			constexpr uint32_t l   = n - 1U;

			constexpr uint32_t clk_val =
				(((pre - 1U) & 0x1FFFU) << detail::SPI_CLKDIV_PRE_SHIFT) |
				(((n   - 1U) & 0x3FU)   << detail::SPI_CLKCNT_N_SHIFT)   |
				((h          & 0x3FU)   << detail::SPI_CLKCNT_H_SHIFT)   |
				((l          & 0x3FU)   << detail::SPI_CLKCNT_L_SHIFT);

			detail::mmio_write(clock_reg, clk_val);
		}
	}

	// Full-duplex multi-byte transfer (1..64 bytes per hardware burst, automatic CS0 framing)
	static void transfer(const uint8_t* tx_buf, uint8_t* rx_buf, size_t len)
	{
		if (len == 0)
		{
			return;
		}

		// Process in chunks of up to 64 bytes (16 x 32-bit W0..W15 registers)
		size_t offset = 0;
		while (offset < len)
		{
			size_t chunk = (len - offset > 64U) ? 64U : (len - offset);
			uint32_t bit_len = static_cast<uint32_t>(chunk * 8U) - 1U;

			detail::mmio_write(mosi_dlen_reg, bit_len);
			detail::mmio_write(miso_dlen_reg, bit_len);

			// Load TX bytes into W0..W15 (little-endian 32-bit words; byte 0 shifts out first)
			size_t words = (chunk + 3U) / 4U;
			for (size_t w = 0; w < words; ++w)
			{
				uint32_t word = 0;
				for (size_t b = 0; b < 4U; ++b)
				{
					size_t idx = offset + (w * 4U) + b;
					uint8_t byte_val = (tx_buf && idx < len) ? tx_buf[idx] : 0x00U;
					word |= (static_cast<uint32_t>(byte_val) << (b * 8U));
				}
				detail::mmio_write(w0_reg + (w * 4U), word);
			}

			// Trigger hardware transfer and wait for completion
			detail::mmio_set_bits(cmd_reg, detail::SPI_USR_BIT);
			while (detail::mmio_read(cmd_reg) & detail::SPI_USR_BIT)
			{
				asm volatile("nop");
			}

			// Read back RX bytes from W0..W15
			if (rx_buf)
			{
				for (size_t w = 0; w < words; ++w)
				{
					uint32_t word = detail::mmio_read(w0_reg + (w * 4U));
					for (size_t b = 0; b < 4U; ++b)
					{
						size_t idx = offset + (w * 4U) + b;
						if (idx < len)
						{
							rx_buf[idx] = static_cast<uint8_t>((word >> (b * 8U)) & 0xFFU);
						}
					}
				}
			}

			offset += chunk;
		}
	}

	// Fast 8-bit full-duplex transfer (MSB-first)
	static uint8_t transfer8(uint8_t tx)
	{
		uint8_t rx = 0;
		transfer(&tx, &rx, 1);
		return rx;
	}

	// Fast 16-bit full-duplex transfer (MSB-first, ideal for 12/16-bit ADCs)
	static uint16_t transfer16(uint16_t tx)
	{
		uint8_t tx_bytes[2] = {
			static_cast<uint8_t>((tx >> 8) & 0xFFU),
			static_cast<uint8_t>(tx & 0xFFU)
		};
		uint8_t rx_bytes[2] = {0, 0};
		transfer(tx_bytes, rx_bytes, 2);
		return (static_cast<uint16_t>(rx_bytes[0]) << 8) | rx_bytes[1];
	}

	// Fast 24-bit full-duplex transfer (MSB-first, ideal for MCP3208 / 18-bit / 24-bit ADCs)
	static uint32_t transfer24(uint32_t tx)
	{
		uint8_t tx_bytes[3] = {
			static_cast<uint8_t>((tx >> 16) & 0xFFU),
			static_cast<uint8_t>((tx >> 8)  & 0xFFU),
			static_cast<uint8_t>(tx & 0xFFU)
		};
		uint8_t rx_bytes[3] = {0, 0, 0};
		transfer(tx_bytes, rx_bytes, 3);
		return (static_cast<uint32_t>(rx_bytes[0]) << 16)
		     | (static_cast<uint32_t>(rx_bytes[1]) << 8)
		     | static_cast<uint32_t>(rx_bytes[2]);
	}

	// Fast 32-bit full-duplex transfer (MSB-first, ideal for 32-bit ADC frames)
	static uint32_t transfer32(uint32_t tx)
	{
		uint8_t tx_bytes[4] = {
			static_cast<uint8_t>((tx >> 24) & 0xFFU),
			static_cast<uint8_t>((tx >> 16) & 0xFFU),
			static_cast<uint8_t>((tx >> 8)  & 0xFFU),
			static_cast<uint8_t>(tx & 0xFFU)
		};
		uint8_t rx_bytes[4] = {0, 0, 0, 0};
		transfer(tx_bytes, rx_bytes, 4);
		return (static_cast<uint32_t>(rx_bytes[0]) << 24)
		     | (static_cast<uint32_t>(rx_bytes[1]) << 16)
		     | (static_cast<uint32_t>(rx_bytes[2]) << 8)
		     | static_cast<uint32_t>(rx_bytes[3]);
	}
};

// Convenient default VSPI (SPI3: SCLK=18, MOSI=23, MISO=19, CS=5) and HSPI (SPI2: SCLK=14, MOSI=13, MISO=12, CS=15)
using VspiDefault = SpiMaster<SpiBus::Spi3, 18, 23, 19, 5>;
using HspiDefault = SpiMaster<SpiBus::Spi2, 14, 13, 12, 15>;

} // namespace esp32::hal

#endif
