from LabControl.GUI.StageUI import StageGUI
import tkinter as tk

if __name__ == "__main__":
    root = tk.Tk()
    app = StageGUI(root)
    root.protocol("WM_DELETE_WINDOW", app.on_close)
    root.mainloop()
