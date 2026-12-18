#ifndef BOARD_CONFIG_HPP
#define BOARD_CONFIG_HPP

#include <cstdint>
#include "ads868x.hpp"
#include "boxcar.hpp"
#include "spi.hpp"
#include "timer.hpp"

namespace board {

// GPIO Pin Assignments
constexpr uint8_t SPI_SCLK_PIN    = 18;
constexpr uint8_t SPI_MOSI_PIN    = 23;
constexpr uint8_t SPI_MISO_PIN    = 19;
constexpr uint8_t ADC1_CS_PIN     = 5;
constexpr uint8_t ADC2_CS_PIN     = 17;
constexpr uint8_t BOXCAR_TRIG_PIN = 4;
constexpr uint8_t BOXCAR_GATE_PIN = 2;

// Timing & Reference Constants
constexpr uint32_t NS_PER_TICK    = 50U;   // Timer0_1 at 20 MHz (Divider = 2)
constexpr uint32_t ADC_VREF_MV    = 4096U; // 4.096 V internal reference

// Peripheral & Driver Type Aliases
using SharedAdcSpi = esp32::hal::SpiMaster<
	esp32::hal::SpiBus::Spi3,
	SPI_SCLK_PIN,
	SPI_MOSI_PIN,
	SPI_MISO_PIN,
	ADC1_CS_PIN,
	false // Manual CS control for multi-device bus
>;

using Adc1   = esp32::hal::Ads868x<SharedAdcSpi, ADC1_CS_PIN, 1U>;
using Adc2   = esp32::hal::Ads868x<SharedAdcSpi, ADC2_CS_PIN, 1U>;
using Boxcar = esp32::hal::BoxcarController<
	BOXCAR_TRIG_PIN,
	BOXCAR_GATE_PIN,
	esp32::hal::Timer0_1,
	Adc1,
	Adc2,
	NS_PER_TICK
>;

} // namespace board

#endif // BOARD_CONFIG_HPP
