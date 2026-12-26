# Enough independent functions for several parallel phases in one build.
set -eu
{
    i=0
    while [ "$i" -lt 512 ]; do
        echo "value$i: fn(x: Int) -> Int { x + $i }"
        i=$((i + 1))
    done
    echo 'run: fn() {'
    echo '    ^total: 0'
    i=0
    while [ "$i" -lt 512 ]; do
        echo "    total += value$i(1)"
        i=$((i + 1))
    done
    echo '    print(total)'
    echo '}'
} > widths.jet
