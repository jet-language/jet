# Each line of policy.txt is one field of the declared policy, as the step
# finds it from inside the sandbox. Only shell builtins run: the sandbox holds
# no other program.
seen() { printf '%s=%s\n' "$1" "$2" >> policy.txt; }
: > policy.txt

# filesystem: no host file outside the work tree is visible, and nothing
# outside it is writable. The write uses `printf`, not the special builtin
# `:`, whose failed redirection would end a POSIX shell.
if { read -r _ < /etc/passwd; } 2>/dev/null; then seen host-files readable; else seen host-files denied; fi
if { printf '' > /nix/store/.jet-sandbox-probe; } 2>/dev/null; then seen outside-write allowed; else seen outside-write denied; fi

# network: a private network namespace has only its loopback interface.
nets=''
while read -r name rest; do
    case $name in *:*) nets="$nets${name%%:*} " ;; esac
done < /proc/net/dev
seen network "${nets% }"

# process: a private pid namespace numbers the step from its own init.
if [ "$$" -le 2 ]; then seen process private-pid; else seen process host-pid; fi

# environment: cleared, with the sandbox's fixed HOME.
if [ -z "${SECRET+set}" ] && [ "$HOME" = /homeless-shelter ]; then seen environment clear; else seen environment inherited; fi

# devices: a private /dev holds no kernel log.
if [ -e /dev/kmsg ]; then seen devices host; else seen devices private; fi

# privilege: no new privileges and no effective capabilities.
nnp=''
caps=''
while read -r key value; do
    case $key in
        NoNewPrivs:) nnp=$value ;;
        CapEff:) caps=$value ;;
    esac
done < /proc/self/status
seen privilege "no-new-privs=$nnp,capabilities=$caps"

# resources: /tmp is a 64 MiB tmpfs.
tmp=unbounded
while read -r line; do
    case $line in *' /tmp '*size=65536k*) tmp=64MiB ;; esac
done < /proc/self/mountinfo
seen resources "tmp=$tmp"
