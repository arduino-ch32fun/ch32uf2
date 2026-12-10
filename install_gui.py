#!/usr/bin/env python3
"""Select a CH32UF2 part and launch its interactive minichlink installation."""

import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

import install


def launch_terminal(command):
    # minichlink uses console keyboard APIs, including _kbhit on Windows;
    # redirected stdin cannot reliably answer its boot-mode prompts.
    if sys.platform == "win32":
        subprocess.Popen(command, creationflags=subprocess.CREATE_NEW_CONSOLE)
    elif sys.platform == "darwin":
        script = 'tell application "Terminal" to do script ' + json.dumps(shlex.join(command))
        subprocess.run(["osascript", "-e", script], check=True)
    else:
        for terminal, flag in (("x-terminal-emulator", "-e"), ("gnome-terminal", "--"), ("konsole", "-e"), ("xterm", "-e")):
            executable = shutil.which(terminal)
            if executable:
                subprocess.Popen([executable, flag, *command])
                return
        raise ValueError("Install a terminal emulator (for example xterm), or use install.py in a terminal.")


class Installer(ttk.Frame):
    def __init__(self, root):
        super().__init__(root, padding=16)
        self.pack(fill="both", expand=True)
        root.title("CH32UF2 bootloader installer")
        self.targets = install.load_targets()
        self.family = tk.StringVar()
        self.part = tk.StringVar()
        self.target = tk.StringVar()
        self.speed = tk.StringVar(value="hs")
        self.loaders = tk.StringVar(value=str(install.ROOT / ("loaders" if (install.ROOT / "loaders").is_dir() else ".make")))
        self.programmer = tk.StringVar(value=os.environ.get("MINICHLINK", "minichlink"))
        self.serial = tk.StringVar()
        self.family_box = self.combo(0, "Chip family", self.family)
        self.part_box = self.combo(1, "Chip part number", self.part)
        self.target_box = self.combo(2, "USB / build variant", self.target)
        self.speed_box = self.combo(3, "V467 USB speed", self.speed)
        self.speed_box["values"] = ("hs", "fs")
        self.entry(4, "Bootloader directory", self.loaders, True)
        self.entry(5, "Minichlink executable", self.programmer, False)
        self.entry(6, "Probe serial (optional)", self.serial)
        ttk.Label(self, text="Installation opens a terminal for BOOT prompts and progress.\n"
                  "The boot region is backed up before writing and verified afterward.\n"
                  "Use the patched arduino-ch32fun minichlink build.").grid(row=7, column=0, columnspan=3, sticky="w", pady=12)
        ttk.Button(self, text="Install bootloader…", command=self.start).grid(row=8, column=1, sticky="e")
        self.columnconfigure(1, weight=1)
        self.family_box["values"] = sorted({t.family for t in self.targets.values()})
        self.family_box.bind("<<ComboboxSelected>>", self.update_parts)
        self.part_box.bind("<<ComboboxSelected>>", self.update_variants)
        self.family_box.current(0)
        self.update_parts()

    def combo(self, row, label, variable):
        ttk.Label(self, text=label).grid(row=row, column=0, sticky="w", padx=(0, 12), pady=5)
        box = ttk.Combobox(self, textvariable=variable, state="readonly", width=38)
        box.grid(row=row, column=1, sticky="ew")
        return box

    def entry(self, row, label, variable, directory=None):
        ttk.Label(self, text=label).grid(row=row, column=0, sticky="w", padx=(0, 12), pady=5)
        ttk.Entry(self, textvariable=variable, width=48).grid(row=row, column=1, sticky="ew")
        if directory is not None:
            def browse():
                path = filedialog.askdirectory() if directory else filedialog.askopenfilename()
                if path:
                    variable.set(path)
            ttk.Button(self, text="Browse…", command=browse).grid(row=row, column=2, padx=(8, 0))

    def update_parts(self, event=None):
        self.part_box["values"] = sorted({t.part for t in self.targets.values() if t.family == self.family.get()})
        self.part_box.current(0)
        self.speed_box.configure(state="readonly" if self.family.get() == "CH32V467" else "disabled")
        self.update_variants()

    def update_variants(self, event=None):
        self.target_box["values"] = list(install.part_variants(self.targets, self.part.get()))
        self.target_box.current(0)

    def start(self):
        try:
            target = install.select_target(self.targets, self.part.get(), self.target.get())
            image = install.validate_image(target, install.find_image(target, self.loaders.get(), self.speed.get()))
            executable = install.find_minichlink(self.programmer.get())
            python = Path(sys.executable)
            if python.name.lower() == "pythonw.exe":
                python = python.with_name("python.exe")
            command = [str(python), str(install.ROOT / "install.py"), "--target", target.part,
                       "--variant", target.variant,
                       "--image", str(image), "--minichlink", executable, "--pause"]
            if self.serial.get().strip():
                command += ["--serial", self.serial.get().strip()]
            launch_terminal(command)
        except (OSError, ValueError, subprocess.CalledProcessError) as error:
            messagebox.showerror("Cannot start installation", str(error))


def main():
    root = tk.Tk()
    Installer(root)
    root.mainloop()


if __name__ == "__main__":
    main()
