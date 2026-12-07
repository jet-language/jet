# Runs the program that panics in raw mode on this terminal, then reads the
# terminal's mode once it has ended: line input and echo must both be back.
"$1" run --quiet main.jet
if stty -a | grep -E -q -- '(^| )-(icanon|echo)( |;|$)'; then
    echo "terminal left raw"
else
    echo "terminal restored"
fi
