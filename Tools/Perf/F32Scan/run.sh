#!/usr/bin/env bash
# Exhaustive binary32 scan: every one of the 2^32 binary32 inputs of a core.math
# F32 function, checked against the correctly rounded result MPFR gives. The
# receipt shows whether the function is correctly rounded to nearest. A
# function of two operands (pow, hypot, atan2, ...) is scanned over every first
# operand with one derived second operand each (check.c's `second`), and their receipt says so.
#
# usage: Tools/Perf/F32Scan/run.sh [--jet PATH] [--out DIR] [--jobs N]
#                                  [--threads N] [--chunk-bits B]
#                                  [--chunks FIRST-LAST] FUNCTION...
# Defaults: --jet target-rel4/release/jet, --out $JET_SCRATCH_ROOT/f32scan,
#           --jobs 1, --chunk-bits 24 (256 chunks of 2^24 inputs), every chunk.
# --threads caps the threads of the one `jet build`; --chunks FIRST-LAST
# scans only those chunk indices (a sample, or one machine's share).
# FUNCTION is one of the names check.c and scan.jet both know (exp, log1p,
# sinpi, tgamma, ...; run with no FUNCTION for the list).
#
# Each chunk pipes scan.jet, built once with `jet build -O2`, into check.c. A
# pipeline keeps about two cores busy, so --jobs N uses about 2N cores. A
# finished chunk leaves $out/FUNCTION/cB-NNNN.txt (B the chunk bits): its first
# 100 MISROUNDED lines, its summary line (function, lo, hi, inputs,
# misrounded) and the seconds it took. A rerun skips finished chunks, so an
# interrupted scan resumes where it stopped, also inside a chunk: each sixteenth
# of one is kept (cB-NNNN.txt.pP) until the chunk is whole. Delete $out/FUNCTION to rescan
# after a change to Core. After each run the script rewrites
# $out/FUNCTION.receipt from the chunk files of the same chunk bits: complete
# (all 2^32 inputs) or partial, the inputs scanned, the misrounded count, the
# toolchain, the MPFR and GMP versions and every recorded MISROUNDED line.
#
# check.c needs MPFR 4.2 or newer (mpfr_sinpi and the other pi, 2m1 and 10m1
# functions) and GMP, built for the same C library as $CC (default cc). The
# compile flags come from $MPFR_FLAGS, else `pkg-config --cflags --libs mpfr`,
# else plain -lmpfr -lgmp. Where the headers and the libraries live in
# separate prefixes, set MPFR_FLAGS to the -I, -L and -Wl,-rpath flags of both.
#
# Exit: 0 every scanned input correctly rounded, 1 some input misrounded,
# 2 a chunk failed (it is left unfinished), 64 usage, 69 a missing tool.
set -u
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
jet=$root/target-rel4/release/jet
jobs=1
chunk_bits=24
chunks=
threads=()
. "$root/Tools/Agent/roots.sh"
out=$JET_SCRATCH_ROOT/f32scan
functions=()
while [ $# -gt 0 ]; do
  case "$1" in
    --jet) jet=$2; shift 2 ;;
    --out) out=$2; shift 2 ;;
    --jobs) jobs=$2; shift 2 ;;
    --chunk-bits) chunk_bits=$2; shift 2 ;;
    --chunks) chunks=$2; shift 2 ;;
    --threads) threads=(--threads "$2"); shift 2 ;;
    -*) echo "unknown argument $1" >&2; exit 64 ;;
    *) functions+=("$1"); shift ;;
  esac
done
known=$(awk -F'"' '/^    \{"/ { for (i = 2; i <= NF; i += 2) printf "%s ", $i }' "$here/check.c")
if [ ${#functions[@]} -eq 0 ]; then
  echo "usage: run.sh [options] FUNCTION...; functions: $known" >&2
  exit 64
fi
for fn in "${functions[@]}"; do
  case " $known" in *" $fn "*) ;; *) echo "no scanned function $fn; functions: $known" >&2; exit 64 ;; esac
done
case "$chunk_bits" in 1[6-9]|2[0-9]|3[0-2]) ;; *) echo "--chunk-bits must be 16 to 32" >&2; exit 64 ;; esac
count=$((1 << (32 - chunk_bits)))
first=0
last=$((count - 1))
if [ -n "$chunks" ]; then
  first=${chunks%-*}
  last=${chunks#*-}
  if ! [ "$first" -ge 0 ] 2> /dev/null || ! [ "$last" -lt "$count" ] 2> /dev/null || [ "$first" -gt "$last" ]; then
    echo "--chunks must be FIRST-LAST within 0-$((count - 1))" >&2
    exit 64
  fi
fi
[ -x "$jet" ] || { echo "missing jet at $jet" >&2; exit 69; }
cc=${CC:-cc}
command -v "$cc" > /dev/null || { echo "missing $cc" >&2; exit 69; }

mkdir -p "$out/bin"
mpfr_flags=${MPFR_FLAGS:-$(pkg-config --cflags --libs mpfr 2> /dev/null || echo -lmpfr -lgmp)}
# shellcheck disable=SC2086
"$cc" -O2 -o "$out/bin/check" "$here/check.c" $mpfr_flags || { echo "check.c build failed" >&2; exit 69; }
"$out/bin/check" --version > "$out/bin/reference.txt" || { echo "check does not run; see MPFR_FLAGS above" >&2; exit 69; }
(cd "$here" && "$jet" build --quiet -O2 "${threads[@]}" --output-dir "$out/bin" scan.jet) || { echo "jet build failed" >&2; exit 2; }
"$jet" --version 2>&1 | awk 'NR == 1' > "$out/bin/toolchain.txt"

# chunk FUNCTION INDEX: scan and check one chunk in sixteen parts. A part's file
# appears only when both halves ran to the end, the chunk's when it has all.
chunk() {
  local fn=$1 index=$2 file part i lo size=$((1 << (chunk_bits - 4))) start status
  file=$(printf '%s/%s/c%d-%04d.txt' "$out" "$fn" "$chunk_bits" "$index")
  [ -f "$file" ] && return 0
  set -o pipefail
  for i in {0..15}; do
    part=$file.p$i
    [ -f "$part" ] && continue
    lo=$(((index << chunk_bits) + i * size))
    start=$(date +%s%N)
    "$out/bin/scan" "$fn" "$lo" $((lo + size)) | "$out/bin/check" "$fn" "$lo" $((lo + size)) > "$part.tmp"
    status=$?
    if [ $status -gt 1 ]; then
      echo "$fn chunk $index part $i failed with exit $status" >&2
      rm -f "$part.tmp"
      return 1
    fi
    echo "ms $((($(date +%s%N) - start) / 1000000))" >> "$part.tmp"
    mv "$part.tmp" "$part"
  done
  awk -v fn="$fn" -v lo=$((index << chunk_bits)) -v hi=$(((index + 1) << chunk_bits)) '
    /^MISROUNDED / { if (++n <= 100) print }
    $1 == fn && NF == 5 { inputs += $4; wrong += $5 }
    /^ms / { ms += $2 }
    END { print fn, lo, hi, inputs + 0, wrong + 0; print "seconds " int(ms / 1000 + 0.5); exit inputs != hi - lo }
  ' "$file".p{0..15} > "$file.tmp" || { echo "$fn chunk $index: its parts do not add up" >&2; return 1; }
  mv "$file.tmp" "$file" && rm -f "$file".p*
}
export -f chunk
export out chunk_bits

chunk_failed=0
misrounded=0
for fn in "${functions[@]}"; do
  mkdir -p "$out/$fn"
  seq "$first" "$last" | xargs -P "$jobs" -I{} bash -c 'chunk "$0" "$1"' "$fn" {} || chunk_failed=1
  receipt=$out/$fn.receipt
  covers="every binary32 input"
  case "$fn" in pow | powr | pown | rootn | compoundn | hypot | atan2 | atan2pi) covers="every binary32 first operand, one second operand each" ;; esac
  awk -v fn="$fn" -v covers="$covers" -v reference="$(< "$out/bin/reference.txt")" -v toolchain="$(< "$out/bin/toolchain.txt")" '
    $1 == fn && NF == 5 { done++; inputs += $4; wrong += $5 }
    /^seconds / { seconds += $2 }
    /^MISROUNDED / { lines[++n] = $0 }
    END {
      print "f32scan receipt"
      print "function: " fn
      if (inputs == 4294967296) print "status: complete, " covers
      else print "status: partial, " done + 0 " chunks"
      print "inputs: " inputs + 0
      print "misrounded: " wrong + 0
      print "chunk seconds: " seconds + 0
      print "reference: " reference ", precision 24, round to nearest, exponent range [-148, 128], subnormalized"
      print "toolchain: " toolchain
      for (i = 1; i <= n; i++) print lines[i]
    }' "$out/$fn"/c"$chunk_bits"-*.txt > "$receipt" 2> /dev/null || printf 'f32scan receipt\nfunction: %s\nstatus: no finished chunk\n' "$fn" > "$receipt"
  awk 'NR >= 2 && NR <= 6' "$receipt" | paste -sd' '
  awk '$0 == "misrounded: 0" { clean = 1 } END { exit !clean }' "$receipt" || misrounded=1
done
[ $chunk_failed -eq 0 ] || exit 2
exit $misrounded
