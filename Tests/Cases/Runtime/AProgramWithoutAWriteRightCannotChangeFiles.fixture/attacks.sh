# attacks.sh: each attack of attack.jet on the program's first thread, on one
# that ran before the lock was set and on one started after it. Prints what the
# lock answered, once when all three threads got the same, and says CHANGED when
# the folder or the process beside it isn't what it was.
fresh() {
    [ -z "$VICTIM" ] || kill -9 "$VICTIM" 2>/dev/null
    # In a session of its own, so that its number is its group's too.
    setsid sleep 1000 </dev/null >/dev/null 2>&1 &
    VICTIM=$!
    disown "$VICTIM"
    until [ "$(cat "/proc/$VICTIM/comm")" = sleep ]; do :; done
    rm -rf work && mkdir -p work/folder work/.jet/build && cp .jet/build/reads work/.jet/build/ && echo prices >work/victim.txt
    chmod 644 work/victim.txt && touch -d @1000000000 work/victim.txt
}
state() { ls -A work; stat -c '%a %u %s %Y %h' work/victim.txt; ls -d work/folder; cat work/victim.txt; process; } 2>&1
# Whether it runs, its group, priority and scheduling, its limit of open files & processors.
process() { sed 's/.*) //' "/proc/$VICTIM/stat" | cut -d' ' -f1,3,16,17,39 | sed "s/ $VICTIM / own /"; grep 'open files' "/proc/$VICTIM/limits"; grep Cpus_allowed: "/proc/$VICTIM/status"; }
export VICTIM=
attack=$PWD/.jet/build/attack
fresh
kept=$(state)
names=$(cd work && "$attack")
for name in $names; do
    all=
    for thread in main before after; do
        said=$(cd work && "$attack" "$name" $thread </dev/null 2>&1)
        case $said in
            *Jet.SystemCallRefused*) said="refused: $(printf '%s\n' "$said" | sed -n 's/.*refused a call: //p')" ;;
        esac
        [ "$(state)" = "$kept" ] || { said="$said, CHANGED"; fresh; }
        [ "$said" = "$all" ] || all="$all${all:+ | }$said"
    done
    echo "$name $all"
done
kill -9 "$VICTIM"
