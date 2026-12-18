from LabControl.RS232Clients.RS232Client import RS232Client






class ESPBoxCar:

	SENS_MAP = {"test", 10
			}

	def __init__(self, port: str, baudrate: int = 115200, timeout: float = 2.0):
		self.client = RS232Client(port=port, baudrate=baudrate, timeout=timeout)

	def _send_cmd(self, command: str) -> bool:
		return self.client.send(f"{command.strip()}\r", add_crlf=False)

	def _query(self, command: str) -> str:
		if self._send_cmd(command):
			return self.client.read_line()
		return ""

	def connect(self) -> bool:
		if self.client.connect() and self._query("*IDN?") == "UltrafastLab,ESP32-BoxcarHAL,SN0001,1.1.0":
			return True
		return False

	def disconnect(self) -> bool:
		self.client.close()

	def get_id(self) -> str:
		return self._query("*IDN?")

	def reset(self) -> None:
		self.client._send_cmd("*RST")

#	def ??? -> str
#		return self._query("*OPC?")

	def set_trigger_delay(self, delay: float) -> None:
		self.client._send_cmd(f":TRIG:DEL {delay}")

	def get_trigger_delay(self) -> float:
		res = self.client._query(":TRIG:DEL?")
		return float(res) if res else 0.0

	def set_gate_width(self, width_ns: float) -> None:
		self.client._send_cmd(f":GATE:WID {width_ns}")

	def get_gate_width(self) -> float:
		res = self.client._query(":GATE:WID?")
		return float(res) if res else 0.0

	def set_num_acq(self, N_acq: int) -> None:
		self._send_cmd(f":ACQ:AVG {N_acq}")

	def get_num_acq(self) -> int:
		res = self._query(":ACQ:AVG?")
		return int(res) if res else 0.0

	def get_acq_count(self) -> int:
		res = self._query(":ACQ:COUN?")
		return int(res) if res else 0.0

	def Acquire(self) -> None:
		self._send_cmd("INIT")

	def Abort(self) -> None:
		self._send_cmd("ABOR")

	def trigger(self) -> None:
		self._send_cmd(":TRIG")

	def get_adc_data(self) -> float:
		res = self._query(":FETC?")
		return float(res) if res else 0.0

	def get_raw_adc_data(self) -> float:
		res = self._query(":FETC:RAW?")
		return float(res) if res else 0.0

	def aqcuire_signal(self) -> float:
		res = self._query(":MEAS:CH1?")
		return float(res) if res else 0.0

	def aqcuire_background(self) -> float:
		res = self._query(":MEAS:CH2?")
		return float(res) if res else 0.0

	def set_signal_range(self, Range: str) -> None:
		return self._query(f":SENS:CH1:RANG {SENS_MAP[Range]}")

	def set_background_range(self, Range: str) -> None:
		self._send_cmd(f":SENS:CH2:RANG {SENS_MAP[Range]}")
