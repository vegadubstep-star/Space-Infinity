#!/usr/bin/env python3
"""Initialise standard WM atoms for JUCE tests on a private Xvfb display.

A bare X server has no window manager to intern WM_PROTOCOLS and related atoms.
JUCE queries them with only_if_exists, then uses them for temporary test peers.
This does not install a window manager, alter properties, or ignore X11 errors.
"""
import argparse
import ctypes
import os
from pathlib import Path
import re

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--display", default=os.environ.get("DISPLAY"))
parser.add_argument("--juce", type=Path, required=True, help="JUCE source root")
args = parser.parse_args()
if not args.display:
    parser.error("Set DISPLAY or pass --display for the private test X server")
source = args.juce / "modules/juce_gui_basics/native/juce_XWindowSystem_linux.cpp"
names = sorted(set(re.findall(r'getIfExists\s*\(display,\s*"([^"]+)"', source.read_text())))
if not names:
    parser.error("No standard atoms found in the supplied JUCE source")
x11 = ctypes.CDLL("libX11.so.6")
x11.XOpenDisplay.argtypes = [ctypes.c_char_p]
x11.XOpenDisplay.restype = ctypes.c_void_p
x11.XInternAtom.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int]
x11.XInternAtom.restype = ctypes.c_ulong
x11.XCloseDisplay.argtypes = [ctypes.c_void_p]
display = x11.XOpenDisplay(args.display.encode())
if not display:
    parser.error(f"Cannot connect to test display {args.display}")
try:
    for name in names:
        if not x11.XInternAtom(display, name.encode(), 0):
            raise RuntimeError(f"Cannot initialise {name}")
finally:
    x11.XCloseDisplay(display)
print(f"Initialised {len(names)} standard WM atoms on {args.display}")
