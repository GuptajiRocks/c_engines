#!/bin/bash

set -e

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$PROJECT_DIR"

echo "════════════════════════════════════════"
echo "Hardware Emulation Lab - Build Script"
echo "════════════════════════════════════════"

# Colors
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

echo -e "${YELLOW}[*] Building Phase 1: PCIe Device...${NC}"
make clean
make device
make tests

echo -e "${GREEN}[✓] Build complete!${NC}"
echo ""
echo "Available commands:"
echo "  make run-tests   - Execute tests"
echo "  make debug       - Run tests under GDB"
echo "  make clean       - Remove build artifacts"
echo ""
