import tkinter as tk
from tkinter import messagebox, ttk
from typing import List
import serial.tools.list_ports

from LabControl.Devices.Stage import Stage

class StageGUI:

	def __init__(self, root: tk.Tk):
		self.root = root
		self.root.title("Stage control")
		self.root.geometry("220x340")

		self.stage: stage | None = None
		self.is_running = False

		self._build_ui()

	@staticmethod
	def _get_available_ports() -> List[str]:
		ports = [port.device for port in serial.tools.list_ports.comports()]
		return ports if ports else ["/dev/ttyUSB0", "/dev/AMCtty0"]

	def _refresh_ports(self, event=None) -> None:
		available = self._get_available_ports()

	def _build_ui(self) -> None:
		main_frame = ttk.Frame(self.root, padding=10)
		main_frame.pack(fill=tk.BOTH, expand=True)

		hw_frame = ttk.LabelFrame(main_frame, text="Hardware Ports", padding=10)
		hw_frame.pack(fill=tk.X, pady=(0,10))

		ports_list = self._get_available_ports()

		ttk.Label(hw_frame, text="Stage Port:").grid(row=0, column=0, sticky=tk.W, pady=2)
		self.stage_port_var = tk.StringVar(value=ports_list[0])
		self.stage_port_cb = ttk.Combobox(
				hw_frame, textvariable=self.stage_port_var, values=ports_list, width=15)
		self.stage_port_cb.grid(row=0, column=1, sticky=tk.E, pady=2)
		self.stage_port_cb.bind("<Button-1>", self._refresh_ports)

		self.btn_connect = ttk.Button(
				hw_frame, text="Connect Stage", command=self._connect_stage
				)
		self.btn_connect.grid(row=2, column=0, columnspan=2, pady=(8, 0), sticky=tk.EW)

		self.move_abs_frame = ttk.LabelFrame(main_frame, text="Absolute move", padding=10)
		self.move_abs_frame.pack(fill=tk.X, pady=(0,10))

		self.move_abs_var = tk.StringVar(value="0")
		self.move_abs_entry = ttk.Entry(self.move_abs_frame, textvariable=self.move_abs_var, width=13)
		self.move_abs_entry.grid(row=0, column=0, pady=(8, 0), padx=10, sticky=tk.E)
		self.move_abs_btn = ttk.Button(self.move_abs_frame, text="Move", command=self._move_absolute, state=tk.DISABLED)
		self.move_abs_btn.grid(row=0, column=1, pady=(8,0), padx=10, sticky=tk.W)

		self.move_rel_frame = ttk.LabelFrame(main_frame, text="Relative move", padding=10)
		self.move_rel_frame.pack(fill=tk.X, pady=(0,10))

		self.move_rel_var = tk.StringVar(value="0")
		self.move_rel_entry = ttk.Entry(self.move_rel_frame, textvariable=self.move_rel_var, width=10)
		self.move_rel_entry.grid(row=0, column=1, padx=(5,5), pady=2)

		self.move_rel_forward = ttk.Button(self.move_rel_frame, text="<", state=tk.DISABLED, command=self._move_forward, width=6)
		self.move_rel_forward.grid(row=0, column=0, padx=2, pady=2, sticky=tk.W)

		self.move_rel_backward = ttk.Button(self.move_rel_frame, text=">", state=tk.DISABLED, command=self._move_backward, width=6)
		self.move_rel_backward.grid(row=0, column=2, padx=2, pady=2, sticky=tk.E)

		self.stop_btn = ttk.Button(main_frame, text="Stop", state=tk.DISABLED, command=self._stop)
		self.stop_btn.pack(fill=tk.X, pady=(5, 0))

		self.home_btn = ttk.Button(main_frame, text="Home", state=tk.DISABLED, command=self._home)
		self.home_btn.pack(fill=tk.X, pady=(5, 0))

		self.status_label = ttk.Label(main_frame, text="Status: Disconnected", foreground="gray")
		self.status_label.pack(anchor=tk.W, pady=(5, 0))



	def _connect_stage(self) -> None:
		try:
			self.stage = Stage()
			self.stage.connect(self.stage_port_var.get())
			self.status_label.config(text="Status: Connected", foreground="green")

			self.move_abs_btn(state=tk.NORMAL)
			self.move_rel_forward(state=tk.NORMAL)
			self.move_rel_backward(state=tk.NORMAL)
			self.stop_btn(state=tk.NORMAL)
			self.home_btn(state=tk.NORMAL)
			self.btn_connect(state=tk.DISABLED)
		except Exception as e:
			messagebox.showerror("Connection Error", f"Failed to connect: {e}")
			self.status_label.config(text="Status: Connection Failed", foreground="red")

	def _move_absolute(self) -> None:
		pos = self.move_abs_var.get()
		self.stage.move(f"={pos}")

	def _move_forward(self) -> None:
		step = self.move_rel_var.get()
		self.stage.move(f"+{step}")

	def _move_backward(self) -> None:
		step = self.move_rel_var.get()
		self.stage.move(f"-{step}")

	def _stop(self) -> None:
		self.stage.stop()

	def _home(self) -> None:
		self.stage.home()

	def on_close(self) -> None:
		if self.stage:
			try:
				self.stage.disconnect()
			except Exception:
				pass
		self.root.destroy()
