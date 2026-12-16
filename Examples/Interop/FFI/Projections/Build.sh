#!/bin/sh
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
jet=${JET:-"$root/../../../../Tools/Agent/JetEnv.jet"}
cc=${CC:-cc}

(cd "$root/C" && "$jet" build --lib guest.jet)

"$cc" -std=c11 -I"$root/C/.jet/build" \
    "$root/C/Host.c" "$root/C/.jet/build/libprojection_c.a" \
    -ldl -lpthread -lm -o "$root/C/host"
"$root/C/host"
