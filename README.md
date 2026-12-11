# AEAD benchmark on emulated ARM Cortex-M3 (QEMU)

Compares Ascon-AEAD128 (ascon-c commit 446347f, reports CRYPTO_VERSION 1.3.0;
ref and armv7m), AES-128-GCM and ChaCha20-Poly1305 (Mbed TLS 3.6.2) as
bare-metal firmware on QEMU lm3s6965evb.

## Setup (WSL2 Ubuntu 26.04 "Resolute Raccoon")
    sudo apt-get update
    sudo apt-get install -y gcc-arm-none-eabi libnewlib-arm-none-eabi qemu-system-arm \
        libglib2.0-dev pkg-config python3 python3-matplotlib gh

    mkdir -p deps && cd deps
    git clone https://github.com/ascon/ascon-c.git
    (cd ascon-c && git checkout 446347f21b209f3921c65ece70027c366cbe1693)
    git clone -b v3.6.2 https://github.com/Mbed-TLS/mbedtls.git
    # fetch qemu-plugin.h matching your installed QEMU (check: qemu-system-arm --version)
    curl -O https://raw.githubusercontent.com/qemu/qemu/v10.2.1/include/qemu/qemu-plugin.h
    cd ..

Dependencies are pinned exactly, not just by tag/branch:
- `ascon-c` commit `446347f21b209f3921c65ece70027c366cbe1693` (reports `CRYPTO_VERSION "1.3.0"`)
- Mbed TLS tag `v3.6.2`

    cd plugin && gcc -shared -fPIC -O2 -I ../deps $(pkg-config --cflags glib-2.0) -o libinsncount.so insncount.c && cd ..

`build.sh` and `run.sh` resolve `deps/`, `plugin/` and all sources relative to
their own location (`$(dirname "${BASH_SOURCE[0]}")`), so the repo can live
anywhere; no path edits needed.

Versions this was last verified against (WSL2 Ubuntu 26.04):
- `arm-none-eabi-gcc` 14.2.1 20241119 (15:14.2.rel1-1)
- `libnewlib-arm-none-eabi` 4.6.0.20260123-1
- `qemu-system-arm` 10.2.1 (Debian 1:10.2.1+ds-1ubuntu3.3) — `qemu-plugin.h` pulled from upstream tag `v10.2.1`
- `libglib2.0-dev` 2.88.0-1ubuntu0.1
- `python3` / `python3-matplotlib` 3.10.7+dfsg1
- `gh` 2.46.0

**QEMU plugin API note:** `plugin/insncount.c` originally used
`qemu_plugin_register_vcpu_tb_exec_inline()`, which newer QEMU removed in
favour of a per-vCPU "scoreboard" API
(`qemu_plugin_register_vcpu_tb_exec_inline_per_vcpu()` +
`qemu_plugin_scoreboard_new()`/`qemu_plugin_u64_sum()`). The plugin here is
written against that current API so it builds against QEMU 10.2.1; the
counting logic (sum of executed instructions per translation block) is
unchanged.

## Run
    python3 experiments.py   # all experiments -> results/results.json
    python3 figures.py       # figures from results/results.json

## Modes (bench.c)
MODE 0 size probe, 1 known-answer tests, 2 instruction count, 3 stack painting, 4 bit-flip tamper test.
ALG 1 Ascon ref, 2 Ascon armv7m, 3 AES-128-GCM, 4 ChaCha20-Poly1305.

Toolchain used for the original paper results: QEMU 8.2.2, arm-none-eabi-gcc 13.2.1, newlib-nano,
ascon-c commit 446347f21b209f3921c65ece70027c366cbe1693, Mbed TLS tag v3.6.2.

`results/results.json` (the original run) was produced with exactly these pinned
commits — ascon-c `446347f21b209f3921c65ece70027c366cbe1693` (2026-01-28) and
Mbed TLS `107ea89` (tag `v3.6.2`) — built with GCC 13.2.1 and run under QEMU 8.2.2,
per `git log -1` recorded in that build environment before the experiments.

## Local reproduction

`results/results_local.json` and `results/fig1_insn_per_byte_local.png` /
`fig2_code_size_local.png` are a from-scratch rerun on the WSL2 setup above,
using the exact same pinned dependencies (ascon-c `446347f...`, Mbed TLS
`v3.6.2`) as the original paper run, so the only variables are the toolchain
(GCC 14.2.1 / QEMU 10.2.1 here vs. GCC 13.2.1 / QEMU 8.2.2 originally) and the
machine. `results/results.json` and the other `results/fig*.png` are
untouched from the original paper run.

Instruction counts at `-O2` are within ~0.05-5.6% of the original run for all
four algorithms (local always slightly lower — consistent with the newer,
tighter-codegen GCC 14.2.1 vs. the paper's 13.2.1), and the qualitative
ranking (Ascon ARMv7-M fastest at 16 B, ChaCha20-Poly1305 fastest from 64 B,
AES-128-GCM slowest at 1024 B) is unchanged. The tamper campaign (MODE=4)
matches exactly: all four algorithms reject every single-bit flip in
ciphertext/tag/AD/nonce, and both Ascon implementations still leave the
correctly-decrypted plaintext in the output buffer on a tag-only failure
(`plaintext_left=128`) while both Mbed TLS algorithms zero it
(`plaintext_left=0`).

Ascon ref's code size at `-Os` is the one outlier (+432 bytes vs. the
original run), attributed to the GCC 13.2.1 -> 14.2.1 change rather than the
dependency (both runs built the same ascon-c commit) — everything built from
Mbed TLS stays within ±76 bytes under the same GCC change, so the Ascon
reference C path is evidently more sensitive to this GCC version bump than
the armv7m-optimised path or Mbed TLS.
