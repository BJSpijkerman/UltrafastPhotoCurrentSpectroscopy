#ifndef ADS868X_HPP
#define ADS868X_HPP

#include <cstdint>
#include "gpio.hpp"
#include "spi.hpp"
#include "timer.hpp"

namespace esp32::hal {

enum class Ads868xRange : uint8_t
{
	Bipolar3Vref     = 0x00U, // +/- 12.288 V (with 4.096 V ref)
	Bipolar2_5Vref   = 0x01U, // +/- 10.240 V
	Bipolar1_5Vref   = 0x02U, // +/-  6.144 V
	Bipolar1_25Vref  = 0x03U, // +/-  5.120 V
	Bipolar0_625Vref = 0x04U, // +/-  2.560 V
	Unipolar3Vref    = 0x08U, // 0 to 12.288 V
	Unipolar2_5Vref  = 0x09U, // 0 to 10.240 V
	Unipolar1_5Vref  = 0x0AU, // 0 to  6.144 V
	Unipolar1_25Vref = 0x0BU  // 0 to  5.120 V
};

namespace detail {

constexpr uint8_t ADS868X_REG_DEVICE_ID   = 0x00U;
constexpr uint8_t ADS868X_REG_RST_PWRCTL  = 0x04U;
constexpr uint8_t ADS868X_REG_SDI_CTL     = 0x08U;
constexpr uint8_t ADS868X_REG_SDO_CTL     = 0x0CU;
constexpr uint8_t ADS868X_REG_DATAOUT_CTL = 0x10U;
constexpr uint8_t ADS868X_REG_RANGE_SEL   = 0x14U;

constexpr uint8_t ADS868X_CMD_NOP         = 0x00U;
constexpr uint8_t ADS868X_CMD_READ_HWORD  = 0xC8U;
constexpr uint8_t ADS868X_CMD_WRITE_HWORD = 0xD0U;

} // namespace detail

// Bare-metal ADS868x driver bound to a shared SpiMaster bus and a dedicated CONVST/CS GPIO pin.
// ConvTimeUs: 1 us for ADS8681/ADS8685, 5 us for ADS8689.
template <typename SpiBusType, uint8_t CsPin, uint32_t ConvTimeUs = 1U>
class Ads868x
{
	static inline Ads868xRange current_range_ = Ads868xRange::Bipolar3Vref;
	static inline uint32_t     vref_mv_       = 4096U; // Fixed-point mV (avoids FPU in ISRs)

	static uint32_t transfer_frame(uint32_t tx_word)
	{
		Gpio<CsPin>::set_low();
		uint32_t rx_word = SpiBusType::transfer32(tx_word);
		Gpio<CsPin>::set_high(); // Rising edge triggers conversion

		// Wait t_conv_max (uses 1 MHz Timer0_0)
		Timer0_0::delay_us(ConvTimeUs);
		return rx_word;
	}

public:
	static void init(uint32_t vref_mv = 4096U)
	{
		vref_mv_ = vref_mv;
		current_range_ = Ads868xRange::Bipolar3Vref;

		Gpio<CsPin>::template init<PinMode::Output>();
		Gpio<CsPin>::set_high();

		// Dummy NOP frame to sync interface and complete initial conversion
		transfer_frame(0x00000000U);
	}

	static void write_hword(uint8_t reg_addr, uint16_t data)
	{
		uint32_t cmd = (static_cast<uint32_t>(detail::ADS868X_CMD_WRITE_HWORD & 0xFEU) << 24) |
		               (static_cast<uint32_t>(reg_addr & 0xFEU) << 16) |
		               static_cast<uint32_t>(data);
		transfer_frame(cmd);
	}

	static uint16_t read_hword(uint8_t reg_addr)
	{
		uint32_t cmd = (static_cast<uint32_t>(detail::ADS868X_CMD_READ_HWORD & 0xFEU) << 24) |
		               (static_cast<uint32_t>(reg_addr & 0xFEU) << 16);

		// Frame F: Issue READ_HWORD
		transfer_frame(cmd);

		// Frame F+1: Clock out register half-word in D[31:16] with NOP
		uint32_t rx = transfer_frame(0x00000000U);
		return static_cast<uint16_t>((rx >> 16) & 0xFFFFU);
	}

	static void set_range(Ads868xRange range, bool use_external_ref = false)
	{
		uint16_t reg_val = static_cast<uint16_t>(range) & 0x0FU;
		if (use_external_ref)
		{
			reg_val |= (1U << 6); // INTREF_DIS = 1
		}
		write_hword(detail::ADS868X_REG_RANGE_SEL, reg_val);
		current_range_ = range;
	}

	// Clock out latest 16-bit straight-binary conversion result and trigger next sample
	static uint16_t read_raw()
	{
		uint32_t rx = transfer_frame(0x00000000U);
		return static_cast<uint16_t>((rx >> 16) & 0xFFFFU);
	}

	// Convert 16-bit code to signed microvolts (uV) without 64-bit division (__divdi3)
	static int32_t code_to_uv(uint16_t raw_code)
	{
		int32_t pfs_uv = 0;
		int32_t nfs_uv = 0;
		int32_t vref_uv = static_cast<int32_t>(vref_mv_) * 1000;

		switch (current_range_)
		{
			case Ads868xRange::Bipolar3Vref:     pfs_uv = vref_uv * 3;       nfs_uv = -pfs_uv; break;
			case Ads868xRange::Bipolar2_5Vref:   pfs_uv = (vref_uv * 5) / 2; nfs_uv = -pfs_uv; break;
			case Ads868xRange::Bipolar1_5Vref:   pfs_uv = (vref_uv * 3) / 2; nfs_uv = -pfs_uv; break;
			case Ads868xRange::Bipolar1_25Vref:  pfs_uv = (vref_uv * 5) / 4; nfs_uv = -pfs_uv; break;
			case Ads868xRange::Bipolar0_625Vref: pfs_uv = (vref_uv * 5) / 8; nfs_uv = -pfs_uv; break;
			case Ads868xRange::Unipolar3Vref:    pfs_uv = vref_uv * 3;       nfs_uv = 0;       break;
			case Ads868xRange::Unipolar2_5Vref:  pfs_uv = (vref_uv * 5) / 2; nfs_uv = 0;       break;
			case Ads868xRange::Unipolar1_5Vref:  pfs_uv = (vref_uv * 3) / 2; nfs_uv = 0;       break;
			case Ads868xRange::Unipolar1_25Vref: pfs_uv = (vref_uv * 5) / 4; nfs_uv = 0;       break;
		}

		// 64-bit multiply followed by arithmetic shift right 16 (zero 64-bit division)
		int64_t fsr_uv = static_cast<int64_t>(pfs_uv) - static_cast<int64_t>(nfs_uv);
		int32_t offset_uv = static_cast<int32_t>((static_cast<int64_t>(raw_code) * fsr_uv) >> 16);
		return nfs_uv + offset_uv;
	}
};

} // namespace esp32::hal

#endif // ADS868X_HPP
