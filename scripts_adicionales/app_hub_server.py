#!/usr/bin/env python3
"""Compatibility entry point: the App Hub and reinstall server are one server."""
import runpy
from pathlib import Path
runpy.run_path(str(Path(__file__).with_name('artifact_server.py')),run_name='__main__')
