#!/bin/bash
# usage: run.sh ELF  -> prints UART output, INSNS line, and exit code
SCRIPT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
timeout 120 qemu-system-arm -M lm3s6965evb -nographic -monitor none -serial stdio \
  -semihosting-config enable=on,target=native \
  -plugin $SCRIPT_DIR/plugin/libinsncount.so -d plugin -kernel "$1" 2>&1
echo "EXIT $?"
