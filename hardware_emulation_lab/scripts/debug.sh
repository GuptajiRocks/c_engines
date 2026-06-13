#!/bin/bash

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$PROJECT_DIR"

if [ ! -f build/test_pcie ]; then
    echo "Building tests first..."
    make tests
fi

echo "Starting GDB debugger..."
gdb -tui build/test_pcie
