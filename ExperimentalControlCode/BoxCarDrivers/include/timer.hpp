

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
constexpr uintptr_t TIMG_BASE[2] = {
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
constexpr uint32_t TxALARM_EN       = (1U << 10);	// Enable alarm match (cleared by HW on match)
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
