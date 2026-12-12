#!/bin/bash
echo "=== Strata OS Asset & Kernel Automation ==="
./venv/bin/python convert.py
echo "[BUILD] Cleaning and compiling Strata OS with embedded assets..."
make clean
make run
