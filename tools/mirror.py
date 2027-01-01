#!/usr/bin/env python3
"""mirror.py - show the running board's picture in a PC window (no VGA monitor needed).

  python tools\\mirror.py                 live window
  python tools\\mirror.py --snapshot x.ppm   save one frame and exit

The window shows what the firmware has drawn in the board's memory, read over the USB-Blaster; it does not check the
VGA signal itself.  Play with the board's keys and switches as usual.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import time

W, H = 320, 200
ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument("--quartus-bin", default=r"D:\verilog_hater\quartus\bin64")
ap.add_argument("--snapshot")
args = ap.parse_args()

# Quartus cannot open non-ASCII paths: run the scripts from a staging directory under %TEMP%.
stage = os.path.join(tempfile.gettempdir(), "l5_load")
os.makedirs(stage, exist_ok=True)
for name in ("mirror.tcl", "l5_load.tcl"):
    shutil.copy(os.path.join(os.path.dirname(os.path.abspath(__file__)), name), os.path.join(stage, name))
stop = os.path.join(stage, "mirror-%d.stop" % os.getpid())   # per window: closing one must not stop another
if os.path.exists(stop):
    os.remove(stop)
proc = subprocess.Popen([os.path.join(args.quartus_bin, "quartus_stp.exe"), "-t", "mirror.tcl", os.path.basename(stop)], cwd=stage,
                        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")

latest = {"ppm": None, "n": 0, "error": ""}


def reader():
    palette = None
    for line in proc.stdout:
        if line.startswith("P "):
            rgb = bytes.fromhex(line[2:].strip())
            palette = [rgb[3 * i:3 * i + 3] for i in range(256)]
        elif line.startswith("F ") and palette:
            _, frame, data = line.split()
            # highest word first, MSB first: reversing all bytes restores little-endian memory order
            pix = bytes.fromhex(data.zfill(W * H * 2))[::-1]
            latest["ppm"] = b"P6 %d %d 255\n" % (W, H) + b"".join(palette[p] for p in pix)
            latest["n"] += 1
        elif "ERROR" in line or line.startswith("Error"):
            latest["error"] += line


thread = threading.Thread(target=reader, daemon=True)
thread.start()


def shutdown():
    """Let mirror.tcl finish its current read and exit; kill only if it does not."""
    open(stop, "w").close()
    try:
        proc.wait(timeout=10)
    except subprocess.TimeoutExpired:
        proc.kill()


if args.snapshot:
    deadline = time.time() + 60
    while latest["ppm"] is None and time.time() < deadline and thread.is_alive():
        time.sleep(0.1)
    shutdown()
    if latest["ppm"] is None:
        sys.exit("no frame received\n" + latest["error"])
    with open(args.snapshot, "wb") as f:
        f.write(latest["ppm"])
    print("saved", args.snapshot)
    sys.exit(0)

import tkinter as tk

root = tk.Tk()
root.title("DE10-Lite DOOM (JTAG mirror)")
screen = tk.Label(root, text="connecting to the board...", width=80, height=30)
screen.pack()
status = tk.Label(root, anchor="w")
status.pack(fill="x")
shown = {"n": 0, "t": time.time()}


def refresh():
    if latest["n"] != shown["n"]:
        now = time.time()
        img = tk.PhotoImage(data=latest["ppm"], format="PPM").zoom(3)
        screen.configure(image=img, width=W * 3, height=H * 3)
        screen.image = img
        status.configure(text="mirror %.1f fps" % ((latest["n"] - shown["n"]) / max(now - shown["t"], 1e-3)))
        shown.update(n=latest["n"], t=now)
    elif not thread.is_alive():
        status.configure(text="disconnected: " + latest["error"].strip()[-200:])
    root.after(30, refresh)


root.protocol("WM_DELETE_WINDOW", lambda: (shutdown(), root.destroy()))
refresh()
root.mainloop()
