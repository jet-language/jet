set -eu
export LC_ALL=C
# A pipe has no seek offset. Use it as the reference for every IR line.
dump() {
    awk '/^before fn run / { copying=1 } /^\[/ { copying=0 } copying'
}
"$1" "$2" -O1 --opt-dump run --trace main.jet 2>&1 | dump >expected
# Keep the same open description across the compiler and the program.
{
    "$1" "$2" -O1 --opt-dump run --trace main.jet
    if [ "$2" = build ]; then .jet/build/main; fi
    echo end >&2
} 2>report
head -1 report | grep -q '^\[.*\] trace: ' || { head -1 report >&2; exit 1; }
dump <report >actual
cmp expected actual
# The trace counts its own event bytes before the two final counters.
awk '
    NR == 1 { next }
    /^before fn run / { if (stage != 0) exit 1; stage=1 }
    /^after fn run / { if (stage != 1) exit 1; stage=2 }
    /# trace.bytes = / { if (stage != 2 || bytes != $NF) exit 1; stage=3 }
    /^\[/ { bytes += length + 1 }
    /# trace.flushes = / { if (stage != 3) exit 1; stage=4 }
    /Trace summary: / { if (stage != 4) exit 1; stage=5 }
    /^program stderr$/ { if (stage != 5) exit 1; stage=6 }
    /^end$/ { if (stage != 6) exit 1; stage=7 }
    END { if (stage != 7 || $0 != "end") exit 1 }
' report
echo "$2 intact"
