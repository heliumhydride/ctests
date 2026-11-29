#!/bin/sh

CFLAGS="-O2"
CFLAGS="$CFLAGS -std=c11"
CFLAGS="$CFLAGS -Wall -Wextra -Wpedantic -Werror"

set -xe
cc -o vm src/vm.c $CFLAGS
cc -o asm src/asm.c $CFLAGS
{ set +xe; } 2>/dev/null
