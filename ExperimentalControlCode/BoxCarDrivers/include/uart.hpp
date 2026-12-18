

#ifndef UART_HPP
#define UART_HPP

#include <cstdint>
#include <cstddef>
#include "mmio.hpp"

namespace esp32::hal {

enum class UartParity : uint8_t
{
	None,
	Even,
	Odd
};

enum class UartStopBits : uint8_t
{
	One,
	OnePointFive,
	Two
};

namespace detail {

// Classic ESP32 UART Peripheral Base Addresses (UART0, UART1, UART2)
constexpr uintptr_t UART_BASES[3] = {
	0x3FF40000,	// UART0
	0x3FF50000,	// UART1
	0x3FF6E000,	// UART2
};

// Per-UART Register Offsets
constexpr uintptr_t UART_FIFO_OFFSET     = 0x0000;
constexpr uintptr_t UART_INT_CLR_OFFSET  = 0x0010;
constexpr uintptr_t UART_CLKDIV_OFFSET   = 0x0014;
constexpr uintptr_t UART_AUTOBAUD_OFFSET = 0x0018;
constexpr uintptr_t UART_STATUS_OFFSET   = 0x001C;
constexpr uintptr_t UART_CONF0_OFFSET    = 0x0020;

// UART_CONF0 bitfields
constexpr uint32_t UART_PARITY_ODD         = (1U << 0);
constexpr uint32_t UART_PARITY_EN          = (1U << 1);
constexpr uint32_t UART_BIT_NUM_8          = (3U << 2);
constexpr uint32_t UART_STOP_BIT_1         = (1U << 4);
constexpr uint32_t UART_STOP_BIT_1_5       = (2U << 4);
constexpr uint32_t UART_STOP_BIT_2         = (3U << 4);
constexpr uint32_t UART_RXFIFO_RST         = (1U << 17);
constexpr uint32_t UART_TXFIFO_RST         = (1U << 18);
constexpr uint32_t UART_TICK_REF_ALWAYS_ON = (1U << 27);	// 1 = 80 MHz APB_CLK

// Default IO_MUX registers for UART0 native pins (GPIO 1 = U0TXD, GPIO 3 = U0RXD)
constexpr uintptr_t UART0_TX_MUX_REG       = 0x3FF49088;	// IO_MUX_U0TXD_REG
constexpr uintptr_t UART0_RX_MUX_REG       = 0x3FF49084;	// IO_MUX_U0RXD_REG
constexpr uint32_t  UART_MUX_FUNC0         = (0U << 12);	// Native UART0 function
constexpr uint32_t  UART_MUX_FUN_WPU      = (1U << 8);
constexpr uint32_t  UART_MUX_FUN_IE        = (1U << 9);
constexpr uint32_t  UART_MUX_DRV_20MA      = (2U << 10);

// System APB clock frequency (40 MHz)
constexpr uint32_t APB_CLK_HZ = 40'000'000U;

}; // namespace detail

template <uint8_t Port>
class Uart
{
	static_assert(Port < 3, "ESP32 UART port must be 0, 1, or 2.");

	static constexpr uintptr_t base_addr    = detail::UART_BASES[Port];
	static constexpr uintptr_t fifo_reg     = base_addr + detail::UART_FIFO_OFFSET;
	static constexpr uintptr_t int_clr_reg  = base_addr + detail::UART_INT_CLR_OFFSET;
	static constexpr uintptr_t clkdiv_reg   = base_addr + detail::UART_CLKDIV_OFFSET;
	static constexpr uintptr_t autobaud_reg = base_addr + detail::UART_AUTOBAUD_OFFSET;
	static constexpr uintptr_t status_reg   = base_addr + detail::UART_STATUS_OFFSET;
	static constexpr uintptr_t conf0_reg    = base_addr + detail::UART_CONF0_OFFSET;

public:
	template <uint32_t BaudRate = 115200,
		 UartParity Parity = UartParity::None,
		 UartStopBits StopBits = UartStopBits::One>
	static void init()
	{
		static_assert(BaudRate > 0 && BaudRate <= 5'000'000, "Invalid ESP32 UART baud rate.");

		if constexpr (Port == 0)
		{
			// Route GPIO 1 (TX) and GPIO 3 (RX) to native UART0 pads (Function 0)
			detail::mmio_write(detail::UART0_TX_MUX_REG,
					detail::UART_MUX_FUNC0 | detail::UART_MUX_DRV_20MA);
			detail::mmio_write(detail::UART0_RX_MUX_REG,
					detail::UART_MUX_FUNC0 | detail::UART_MUX_FUN_IE | detail::UART_MUX_FUN_WPU);
		}

		// Disable autoboud detection
		detail::mmio_write(autobaud_reg, 0);

		// Compute integer [19:0] and fractional [23:20] clock dividers from 80 MHz APB_CLK
		constexpr uint32_t div_int  = detail::APB_CLK_HZ / BaudRate;
		constexpr uint32_t div_frag = (((detail::APB_CLK_HZ % BaudRate) * 16U) + (BaudRate / 2U)) / BaudRate;
		constexpr uint32_t div_val  = ((div_frag & 0x0FU) << 20) | (div_int & 0xFFFFFU);
		detail::mmio_write(clkdiv_reg, div_val);

		// Build UART_CONF0 register at compile time
		constexpr uint32_t parity_bits = []() constexpr -> uint32_t
		{
			if constexpr (Parity == UartParity::Even)
			{
				return detail::UART_PARITY_EN;
			}
			else if constexpr (Parity == UartParity::Odd)
			{
				return detail::UART_PARITY_EN | detail::UART_PARITY_ODD;
			}
			else
			{
				return 0U;
			}
		}();

		constexpr uint32_t stop_bits = []() constexpr -> uint32_t
		{
			if constexpr (StopBits == UartStopBits::OnePointFive)
			{
				return detail::UART_STOP_BIT_1_5;
			}
			else if constexpr (StopBits == UartStopBits::Two)
			{
				return detail::UART_STOP_BIT_2;
			}
			else
			{
				return detail::UART_STOP_BIT_1;
			}
		}();

		constexpr uint32_t conf0 = detail::UART_TICK_REF_ALWAYS_ON |
					detail::UART_BIT_NUM_8 |
					parity_bits |
					stop_bits;

		// Apply frame format and flush RX/TX FIOs
		detail::mmio_write(conf0_reg, conf0 | detail::UART_RXFIFO_RST | detail::UART_TXFIFO_RST);
		detail::mmio_write(conf0_reg, conf0);

		// Clear any pending interupt flags
		detail::mmio_write(int_clr_reg, 0xFFFFFFFFU);
	}

	static uint8_t tx_fifo_count()
	{
		return static_cast<uint8_t>((detail::mmio_read(status_reg) >> 16) & 0xFFU);
	}

	static uint8_t rx_fifo_count()
	{
		return static_cast<uint8_t>(detail::mmio_read(status_reg) & 0xFFU);
	}

	static bool available()
	{
		return rx_fifo_count() > 0;
	}

	static void putc(char c)
	{
		while (tx_fifo_count() >= 126)
		{
			asm volatile("nop");
		}
		detail::mmio_write(fifo_reg, static_cast<uint8_t>(c));
	}

	static char getc()
	{
		while (!available())
		{
			asm volatile("nop");
		}
		return static_cast<char>(detail::mmio_read(fifo_reg) & 0xFFU);
	}

	static void write(const char* str)
	{
		if (!str)
		{
			return;
		}
		while (*str)
		{
			if (*str == '\n')
			{
				putc('\r');
			}
			putc(*str++);
		}
	}

	static void write_line(const char* str)
	{
		write(str);
		write("\n");
	}

	static void write_u32(uint32_t value)
	{
		if (value == 0)
		{
			putc('0');
			return;
		}

		char buf[11];
		int idx = 0;
		while (value > 0)
		{
			buf[idx++] = static_cast<char>('0' + (value % 10U));
			value /= 10U;
		}

		while (idx > 0)
		{
			putc(buf[--idx]);
		}
	}

	static void write_i32(int32_t value)
	{
		if (value < 0)
		{
			putc('-');
			uint32_t mag = static_cast<uint32_t>(-(value + 1)) + 1U;
			write_u32(mag);
		}
		else
		{
			write_u32(static_cast<uint32_t>(value));
		}
	}

	static void write_hex(uint32_t value)
	{
		static constexpr char hex_digits[] = "0123456789ABCDEF";
		write("0x");
		for (int shift = 28; shift >= 0; shift -= 4)
		{
			putc(hex_digits[(value >> shift) & 0x0FU]);
		}
	}

	static size_t read_line(char* buffer, size_t max_len, bool echo = true)
	{
		if (!buffer || max_len == 0)
		{
			return 0;
		}

		size_t pos = 0;
		while (pos < (max_len - 1))
		{
			char c = getc();

			if (c == '\r' || c =='\n')
			{
				if (echo)
				{
					write("\r\n");
				}
				break;
			}

			if (c == '\b' || c == 0x7F)
			{
				if (pos > 0)
				{
					--pos;
					if (echo)
					{
						write("\b \b");
					}
				}
				continue;
			}

			buffer[pos++] = c;
			if (echo)
			{
				putc(c);
			}
		}

		buffer[pos] = '\0';
		return pos;
	}

	static void flush_tx()
	{
		while (tx_fifo_count() > 0)
		{
			asm volatile("nop");
		}
	}
};

using Uart0 = Uart<0>;
using Uart1 = Uart<1>;
using Uart2 = Uart<2>;

} // namespace esp32::hal

#endif
