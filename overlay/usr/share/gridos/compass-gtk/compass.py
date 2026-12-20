#!/usr/bin/python3
"""Compatibility entry point for the native Compass launcher."""
import os
import sys

launcher = "/usr/local/bin/grid-compass"
os.execv(launcher, [launcher, *sys.argv[1:]])
