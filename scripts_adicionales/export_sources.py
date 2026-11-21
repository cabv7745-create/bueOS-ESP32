#!/usr/bin/env python3
"""Compatibility wrapper; implementation lives in artifact_server.py."""
import pathlib, runpy, sys
sys.argv.insert(1,"export")
runpy.run_path(str(pathlib.Path(__file__).with_name("artifact_server.py")),run_name="__main__")
