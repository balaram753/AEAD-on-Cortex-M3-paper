#!/bin/bash
# usage: build.sh OUT ALG MODE OP PTLEN ITER OPT
set -e
SCRIPT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=$1 ALG=$2 MODE=$3 OP=$4 PTLEN=$5 ITER=$6 OPT=$7
D=$SCRIPT_DIR/deps; A=$D/ascon-c/crypto_aead/asconaead128; M=$D/mbedtls
SRC="$SCRIPT_DIR/startup.c $SCRIPT_DIR/io.c $SCRIPT_DIR/bench.c"; INC=""
case $ALG in
 1) SRC="$SRC $A/ref/aead.c"; INC="-I$A/ref -I$D/ascon-c/tests";;
 2) SRC="$SRC $A/armv7m/aead.c $A/armv7m/permutations.c"; INC="-I$A/armv7m -I$D/ascon-c/tests";;
 3) SRC="$SRC $M/library/aes.c $M/library/gcm.c $M/library/platform_util.c $M/library/block_cipher.c $M/library/constant_time.c $M/library/platform.c";;
 4) SRC="$SRC $M/library/constant_time.c $M/library/chacha20.c $M/library/poly1305.c $M/library/chachapoly.c $M/library/platform_util.c $M/library/platform.c";;
esac
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb $OPT -g -nostdlib -fno-tree-loop-distribute-patterns -ffunction-sections -fdata-sections \
  -DALG=$ALG -DMODE=$MODE -DOP=$OP -DPTLEN=$PTLEN -DITER=$ITER \
  -I$SCRIPT_DIR $INC -I$M/include -I$M/library -DMBEDTLS_CONFIG_FILE='"mbedtls_cfg.h"' \
  -T $SCRIPT_DIR/link.ld -Wl,--gc-sections $SRC -Wl,--start-group -lc_nano -lgcc -Wl,--end-group -o $OUT
