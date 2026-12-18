from LabControl.GUI.LockInUI import LockInGUI
import tkinter as tk

if __name__ == "__main__":
    root = tk.Tk()
    app = LockInGUI(root)
    root.protocol("WM_DELETE_WINDOW", app.on_close)
    root.mainloop()
