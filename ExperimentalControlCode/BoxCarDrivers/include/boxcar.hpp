#ifndef BOXCAR_HPP
#define BOXCAR_HPP

#include <cstdint>
#include "gpio.hpp"
#include "timer.hpp"

namespace esp32::hal {

// Bare-metal Boxcar Integrator & Dual-ADC Acquisition Controller
//
// Template Parameters:
//   TrigPin    : External hardware trigger GPIO (e.g., 4)
//   GatePin    : Boxcar integration gate output GPIO (e.g., 2)
//   TimerType  : Dedicated hardware timer (e.g., Timer0_1 initialized at 20 MHz -> 50 ns/tick)
//   Adc1Type   : First Ads868x<...> instance
//   Adc2Type   : Second Ads868x<...> instance
//   NsPerTick  : Timer tick resolution in nanoseconds (default 50 ns for Divider=2 at 40 MHz APB)
template <uint8_t TrigPin,
          uint8_t GatePin,
          typename TimerType,
          typename Adc1Type,
          typename Adc2Type,
          uint32_t NsPerTick = 50U>
class BoxcarController
{
	static_assert(NsPerTick > 0U, "NsPerTick must be greater than zero.");

	enum class Phase : uint8_t
	{
		Idle,
		Delay,
		GateOpen
	};

	static inline volatile Phase    phase_           = Phase::Idle;
	static inline volatile bool     armed_           = false;
	static inline volatile uint32_t delay_ns_        = 1000U;	// Default 1.0 us
	static inline volatile uint32_t gate_width_ns_   = 5000U;	// Default 5.0 us
	static inline volatile uint32_t target_shots_    = 64U;		// Default 64 shots
	static inline volatile uint32_t shots_captured_  = 0U;

	static inline volatile uint32_t sum_adc1_        = 0ULL;
	static inline volatile uint32_t sum_adc2_        = 0ULL;
	static inline volatile uint16_t last_adc1_       = 0U;
	static inline volatile uint16_t last_adc2_       = 0U;

	static uint32_t ns_to_ticks(uint32_t ns)
	{
		uint32_t ticks = ns / NsPerTick;
		return (ticks < 2U) ? 2U : ticks;
	}

	static void sample_both_adcs()
	{
		// ADS868x samples on CONVST/CS rising edge:
		// 1st frame triggers a fresh conversion of the held integrator voltage;
		// 2nd frame clocks out that exact 16-bit result.
		(void)Adc1Type::read_raw();
		uint16_t s1 = Adc1Type::read_raw();

		(void)Adc2Type::read_raw();
		uint16_t s2 = Adc2Type::read_raw();

		last_adc1_ = s1;
		last_adc2_ = s2;
		sum_adc1_  = sum_adc1_ + s1;
		sum_adc2_  = sum_adc2_ + s2;
	}

	static void on_timer_isr()
	{
		if (phase_ == Phase::Delay)
		{
			// Delay elapsed -> open integration gate and time gate width
			phase_ = Phase::GateOpen;
			Gpio<GatePin>::set_high();
			TimerType::rearm_alarm(ns_to_ticks(gate_width_ns_));
		}
		else if (phase_ == Phase::GateOpen)
		{
			// Gate elapsed -> close gate, acquire both ADCs, and check shot count
			Gpio<GatePin>::set_low();
			TimerType::stop();
			phase_ = Phase::Idle;

			sample_both_adcs();

			uint32_t count = shots_captured_ + 1U;
			shots_captured_ = count;

			// Automatically disarm once requested number of acquisitions is reached
			if (target_shots_ > 0U && count >= target_shots_)
			{
				armed_ = false;
			}
		}
	}

	static void on_trigger_isr()
	{
		// Ignore triggers if disarmed or if a previous shot is still in progress
		if (!armed_ || phase_ != Phase::Idle)
		{
			return;
		}
		trigger_now();
	}

public:
	template <PinInterrupt TrigEdge = PinInterrupt::RisingEdge,
	          PinMode      TrigPull = PinMode::InputPullDown>
	static void init()
	{
		armed_          = false;
		phase_          = Phase::Idle;
		shots_captured_ = 0U;

		Gpio<GatePin>::template init<PinMode::Output>();
		Gpio<GatePin>::set_low();

		// Bind timer alarm once so subsequent shots use fast ISR-safe rearm_alarm()
		TimerType::template init<2, TimerMode::OneShot>();
		TimerType::attach_alarm(1000U, &on_timer_isr);
		TimerType::stop();

		// Configure configurable external hardware trigger pin
		Gpio<TrigPin>::template init<TrigPull>();
		Gpio<TrigPin>::template attach_interrupt<TrigEdge>(&on_trigger_isr);
	}

	// --- Configuration Methods ---

	static void set_delay_ns(uint32_t ns)
	{
		delay_ns_ = (ns / NsPerTick) * NsPerTick;
	}

	static uint32_t delay_ns()
	{
		return delay_ns_;
	}

	static void set_gate_width_ns(uint32_t ns)
	{
		if (ns < (2U * NsPerTick))
		{
			ns = 2U * NsPerTick;
		}
		gate_width_ns_ = (ns / NsPerTick) * NsPerTick;
	}

	static uint32_t gate_width_ns()
	{
		return gate_width_ns_;
	}

	// Set how many external trigger events to acquire before auto-disarming (0 = continuous)
	static void set_num_acquisitions(uint32_t count)
	{
		target_shots_ = count;
	}

	static uint32_t num_acquisitions()
	{
		return target_shots_;
	}

	// --- Acquisition Control ---

	// Clear accumulators and arm external hardware trigger for `target_shots_` acquisitions
	static void arm()
	{
		TimerType::stop();
		Gpio<GatePin>::set_low();

		phase_          = Phase::Idle;
		shots_captured_ = 0U;
		sum_adc1_       = 0ULL;
		sum_adc2_       = 0ULL;
		last_adc1_      = 0U;
		last_adc2_      = 0U;
		armed_          = true;
	}

	// Immediately abort any active gate and disarm external trigger
	static void abort()
	{
		armed_ = false;
		TimerType::stop();
		Gpio<GatePin>::set_low();
		phase_ = Phase::Idle;
	}

	// Execute one boxcar sequence immediately (used by external trigger ISR or software :TRIG)
	static void trigger_now()
	{
		uint32_t d_ticks = delay_ns_ / NsPerTick;
		if (d_ticks >= 2U)
		{
			phase_ = Phase::Delay;
			TimerType::rearm_alarm(d_ticks);
		}
		else
		{
			// Sub-100 ns delay: open gate immediately
			phase_ = Phase::GateOpen;
			Gpio<GatePin>::set_high();
			TimerType::rearm_alarm(ns_to_ticks(gate_width_ns_));
		}
	}

	// --- Status & Readout ---

	static bool is_armed()
	{
		return armed_;
	}

	static bool is_complete()
	{
		return (!armed_) && (target_shots_ > 0U) && (shots_captured_ >= target_shots_);
	}

	static uint32_t shots_captured()
	{
		return shots_captured_;
	}

	static uint16_t last_raw_adc1()
	{
		return last_adc1_;
	}

	static uint16_t last_raw_adc2()
	{
		return last_adc2_;
	}

	// Mean 16-bit ADC codes across all captured shots
	static uint16_t average_raw_adc1()
	{
		uint32_t n = shots_captured_;
		return (n > 0U) ? static_cast<uint16_t>(sum_adc1_ / n) : 0U;
	}

	static uint16_t average_raw_adc2()
	{
		uint32_t n = shots_captured_;
		return (n > 0U) ? static_cast<uint16_t>(sum_adc2_ / n) : 0U;
	}

	// Mean voltages in signed microvolts (uV)
	static int32_t average_uv_adc1()
	{
		return Adc1Type::code_to_uv(average_raw_adc1());
	}

	static int32_t average_uv_adc2()
	{
		return Adc2Type::code_to_uv(average_raw_adc2());
	}
};

} // namespace esp32::hal

#endif // BOXCAR_HPP
