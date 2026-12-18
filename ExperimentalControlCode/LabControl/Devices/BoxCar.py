from typing import Any, Dict
from LabControl.DeviceDrivers.DeviceFactory import DeviceFactory


class BoxCar:

	def __init__(self):
		self.devices: Any = None

		self.DEVICE_CONFIG: Dict[str, Dict[str, Any]] = {
				"boxcar": {
					"type": "esp32_bc",
					"port": None,
					"baudrate": 115200,
					"timeout": 2.0,
					}
				}

		self.DEVICE_SETTINGS: Dict[str, Any] = {

				}

	def set_baudrate(self, baudrate: int) -> None:
		"""Set baud rate in device configuration."""
		self.DEVICE_CONFIG["box_car"]["baudrate"] = baudrate

	def set_timeout(self, timeout: float) -> None:
		"""Set timeout in device configuration"""
		self.DEVICE_CONFIG["boxcar"]["timeout"] = timeout

	def register(self, port_name: str) -> bool:
		"""Register the port and connect to the boxcar device."""
		self.DEVICE_CONFIG["boxcar"]["port"] = port_name
		self.devices = DeviceFactory.createDevices(self.DEVICE_CONFIG)

		if self.devices.boxcar.connect():
			return True
		return False

	def set_trigger_delay(self, delay: float) -> None:
		"""Set delay between trigger arrival and ADC sample"""
		self.DEVICE_SETTINGS["boxcar"]["trigger_delay"] = delay

	def set_gate_width(self, width_ns: float) -> None:
		"""Specify width of the hardware trigger"""
		self.DEVICE_SETTINGS["boxcar"]["gate_width"] = width_ns

	def set_num_acq(self, N_acq: int) -> None:
		"""Set number of sample to average over"""
		self.DEVICE_SETTINGS["boxcar"]["num_acquire"] = N_acq

	def set_signal_range(self, Range: str) -> None:
		"""Set ADC range of the signal arm"""
		self.DEVICE_SETTINGS["boxcar"]["signal_range"] = Range

	def set_backgroud_range(self, Range: str) -> None:
		"""Set ADC range of the background arm"""
		self.DEVICE_SETTINGS["boxcar"]["signal_range"] = Range

	def configure(self) -> None:
		"""Load new settings to device"""
		self.devices.boxcar.set_trigger_delay(self.DEVICE_SETTINGS["boxcar"]["trigger_delay"])
		self.devices.boxcar.set_gate_width(self.DEVICE_SETTINGS["boxcar"]["gate_width"])
		self.devices.boxcar.set_num_acq(self.DEVICE_SETTINGS["boxcar"]["num_acquire"])
		self.devices.boxcar.set_signal_range(self.DEVICE_SETTINGS["boxcar"]["signal_range"])
		self.devices.boxcar.set_background_range(self.DEVICE_SETTINGS["boxcar"]["background_range"])

	def get_trigger_delay(self) -> float:
		"""Get delay between trigger arrival and ADC sample"""
		return self.devices.boxcar.get_trigger_delay()

	def get_gate_width(self) -> float:
		"""Get specified width of hardware gate"""
		return self.devices.boxcar.get_gate_width()

	def get_num_acq(self) -> int:
		"""Get number of samples to average over"""
		return self.devices.boxcar.get_num_acq()

	def get_acq_count(self) -> int:
		"""Get number of sample averaged over"""
		return self.devices.boxcar.get_num_acq()

	def Acquire(self) -> None:
		"""Start acquisition"""
		self.devices.boxcar.Acquire()

	def Abort(self) -> None:
		"""Stop acquisition"""
		self.devices.boxcar.Abort()

	def trigger(self) -> None:
		"""Manually trigger device"""
		self.devices.boxcar.trigger()

	def get_adc_data(self) -> float:
		"""Get data from ADCs"""
		return self.devices.boxcar.get_adc_data()

	def get_raw_adc_data(self) -> float:
		"""Get raw data from ADCs"""
		return self.devices.boxcar.get_raw_adc_data()

	def acquire_signal(self) -> float:
		"""Acquire on signal arm"""
		return self.devices.boxcar.acquire_signal()

	def acquire_background(self) -> float:
		"""Acquire on background arm"""
		return self.devices.boxcar.acquire_background()

