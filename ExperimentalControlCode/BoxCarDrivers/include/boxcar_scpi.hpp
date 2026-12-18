#ifndef BOXCAR_SCPI_HPP
#define BOXCAR_SCPI_HPP

#include <cstdint>
#include "board_config.hpp"
#include "scpi.hpp"
#include "uart.hpp"

namespace app::scpi {

using esp32::hal::Ads868xRange;
using esp32::hal::ScpiParser;
using esp32::hal::Uart0;
using board::Adc1;
using board::Adc2;
using board::Boxcar;

inline ScpiParser& parser();

namespace detail {

inline bool parse_range_enum(uint32_t val, Ads868xRange& out)
{
	switch (val)
	{
		case 0x00U: out = Ads868xRange::Bipolar3Vref;     return true;
		case 0x01U: out = Ads868xRange::Bipolar2_5Vref;   return true;
		case 0x02U: out = Ads868xRange::Bipolar1_5Vref;   return true;
		case 0x03U: out = Ads868xRange::Bipolar1_25Vref;  return true;
		case 0x04U: out = Ads868xRange::Bipolar0_625Vref; return true;
		case 0x08U: out = Ads868xRange::Unipolar3Vref;    return true;
		case 0x09U: out = Ads868xRange::Unipolar2_5Vref;  return true;
		case 0x0AU: out = Ads868xRange::Unipolar1_5Vref;  return true;
		case 0x0BU: out = Ads868xRange::Unipolar1_25Vref; return true;
		default:    return false;
	}
}

inline bool reject_arg_if_present(const char* arg)
{
	if (arg != nullptr)
	{
		parser().push_error(-108, "Parameter not allowed");
		return true;
	}
	return false;
}

// --- IEEE 488.2 Common Commands ---

inline bool cmd_idn_q(const char* arg)
{
	if (reject_arg_if_present(arg)) return true;
	parser().begin_response();
	Uart0::write("UltrafastLab,ESP32-BoxcarHAL,SN0001,1.1.0");
	return true;
}

inline bool cmd_rst(const char* arg)
{
	if (reject_arg_if_present(arg)) return true;
	Boxcar::abort();
	Boxcar::set_delay_ns(1000U);
	Boxcar::set_gate_width_ns(5000U);
	Boxcar::set_num_acquisitions(64U);
	Adc1::set_range(Ads868xRange::Bipolar3Vref);
	Adc2::set_range(Ads868xRange::Bipolar3Vref);
	return true;
}

inline bool cmd_opc_q(const char* arg)
{
	if (reject_arg_if_present(arg)) return true;
	parser().begin_response();
	Uart0::write(Boxcar::is_armed() ? "0" : "1");
	return true;
}

// --- Trigger & Gate Timing ---

inline bool cmd_trig_del(const char* arg)
{
	uint32_t ns = 0;
	if (!ScpiParser::parse_scaled_u32(arg, 1000U, ns))
	{
		parser().push_error(-104, "Data type error");
		return true;
	}
	Boxcar::set_delay_ns(ns);
	return true;
}

inline bool cmd_trig_del_q(const char* arg)
{
	if (reject_arg_if_present(arg)) return true;
	parser().begin_response();
	Uart0::write_u32(Boxcar::delay_ns());
	return true;
}

inline bool cmd_gate_wid(const char* arg)
{
	uint32_t ns = 0;
	if (!ScpiParser::parse_scaled_u32(arg, 1000U, ns))
	{
		parser().push_error(-104, "Data type error");
		return true;
	}
	if (ns < 100U)
	{
		parser().push_error(-222, "Data out of range");
		return true;
	}
	Boxcar::set_gate_width_ns(ns);
	return true;
}

inline bool cmd_gate_wid_q(const char* arg)
{
	if (reject_arg_if_present(arg)) return true;
	parser().begin_response();
	Uart0::write_u32(Boxcar::gate_width_ns());
	return true;
}

// --- Acquisition Control ---

inline bool cmd_acq_avg(const char* arg)
{
	uint32_t count = 0;
	if (!ScpiParser::parse_u32(arg, count) || count > 65536U)
	{
		parser().push_error(-222, "Data out of range");
		return true;
	}
	Boxcar::set_num_acquisitions(count);
	return true;
}

inline bool cmd_acq_avg_q(const char* arg)
{
	if (reject_arg_if_present(arg)) return true;
	parser().begin_response();
	Uart0::write_u32(Boxcar::num_acquisitions());
	return true;
}

inline bool cmd_acq_coun_q(const char* arg)
{
	if (reject_arg_if_present(arg)) return true;
	parser().begin_response();
	Uart0::write_u32(Boxcar::shots_captured());
	return true;
}

inline bool cmd_init(const char* arg)
{
	if (reject_arg_if_present(arg)) return true;
	Boxcar::arm();
	return true;
}

inline bool cmd_abor(const char* arg)
{
	if (reject_arg_if_present(arg)) return true;
	Boxcar::abort();
	return true;
}

inline bool cmd_trig(const char* arg)
{
	if (reject_arg_if_present(arg)) return true;
	Boxcar::trigger_now();
	return true;
}

// --- Data Readout & ADC Range ---

inline bool cmd_fetc_q(const char* arg)
{
	if (reject_arg_if_present(arg)) return true;
	parser().begin_response();
	Uart0::write_i32(Boxcar::average_uv_adc1());
	Uart0::write(",");
	Uart0::write_i32(Boxcar::average_uv_adc2());
	return true;
}

inline bool cmd_fetc_raw_q(const char* arg)
{
	if (reject_arg_if_present(arg)) return true;
	parser().begin_response();
	Uart0::write_u32(Boxcar::average_raw_adc1());
	Uart0::write(",");
	Uart0::write_u32(Boxcar::average_raw_adc2());
	return true;
}

inline bool cmd_meas_ch1_q(const char* arg)
{
	if (reject_arg_if_present(arg)) return true;
	if (Boxcar::is_armed())
	{
		parser().push_error(-200, "Busy: acquisition armed");
		return true;
	}
	(void)Adc1::read_raw();
	uint16_t raw = Adc1::read_raw();
	parser().begin_response();
	Uart0::write_i32(Adc1::code_to_uv(raw));
	return true;
}

inline bool cmd_meas_ch2_q(const char* arg)
{
	if (reject_arg_if_present(arg)) return true;
	if (Boxcar::is_armed())
	{
		parser().push_error(-200, "Busy: acquisition armed");
		return true;
	}
	(void)Adc2::read_raw();
	uint16_t raw = Adc2::read_raw();
	parser().begin_response();
	Uart0::write_i32(Adc2::code_to_uv(raw));
	return true;
}

inline bool cmd_sens_ch1_rang(const char* arg)
{
	uint32_t val = 0;
	Ads868xRange range;
	if (!ScpiParser::parse_u32(arg, val) || !parse_range_enum(val, range))
	{
		parser().push_error(-222, "Data out of range");
		return true;
	}
	Adc1::set_range(range);
	return true;
}

inline bool cmd_sens_ch2_rang(const char* arg)
{
	uint32_t val = 0;
	Ads868xRange range;
	if (!ScpiParser::parse_u32(arg, val) || !parse_range_enum(val, range))
	{
		parser().push_error(-222, "Data out of range");
		return true;
	}
	Adc2::set_range(range);
	return true;
}

inline constexpr ScpiParser::CommandEntry kCommandTable[] = {
	{"*IDN?",          &cmd_idn_q},
	{"*RST",           &cmd_rst},
	{"*OPC?",          &cmd_opc_q},
	{":TRIG:DEL",      &cmd_trig_del},
	{":TRIG:DEL?",     &cmd_trig_del_q},
	{":GATE:WID",      &cmd_gate_wid},
	{":GATE:WID?",     &cmd_gate_wid_q},
	{":ACQ:AVG",       &cmd_acq_avg},
	{":ACQ:AVG?",      &cmd_acq_avg_q},
	{":ACQ:COUN?",     &cmd_acq_coun_q},
	{":INIT",          &cmd_init},
	{":ABOR",          &cmd_abor},
	{":TRIG",          &cmd_trig},
	{":FETC?",         &cmd_fetc_q},
	{":FETC:RAW?",     &cmd_fetc_raw_q},
	{":MEAS:CH1?",     &cmd_meas_ch1_q},
	{":MEAS:CH2?",     &cmd_meas_ch2_q},
	{":SENS:CH1:RANG", &cmd_sens_ch1_rang},
	{":SENS:CH2:RANG", &cmd_sens_ch2_rang}
};

inline ScpiParser g_instance(
	kCommandTable,
	sizeof(kCommandTable) / sizeof(kCommandTable[0])
);

} // namespace detail

inline ScpiParser& parser()
{
	return detail::g_instance;
}

inline void process_line(char* line)
{
	detail::g_instance.process_line(line);
}

} // namespace app::scpi

#endif // BOXCAR_SCPI_HPP
