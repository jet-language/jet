import fcntl
import os
import resource
import socket
import sys
import tempfile

binary = os.path.abspath(sys.argv[1])


def max_close_fd():
    try:
        soft, _ = resource.getrlimit(resource.RLIMIT_NOFILE)
        if soft > 0:
            return min(soft, 65536)
    except (OSError, ValueError):
        pass
    return 4096


def run_child(args, env, extra_fds=(), close_in_parent=()):
    child_env = dict(os.environ)
    for k in ("LISTEN_PID", "LISTEN_FDS", "LISTEN_FDNAMES"):
        child_env.pop(k, None)
    child_env.update(env)

    out_r, out_w = os.pipe()
    err_r, err_w = os.pipe()
    pid = os.fork()
    if pid == 0:
        try:
            os.close(out_r)
            os.close(err_r)
            os.dup2(out_w, 1)
            os.dup2(err_w, 2)
            os.close(out_w)
            os.close(err_w)

            # Stage extra_fds above [3, 3 + N) with F_DUPFD so dup2 onto
            # 3, 4, ... cannot collide, then close everything >= 3 + N portably.
            n = len(extra_fds)
            staged = [fcntl.fcntl(src_fd, fcntl.F_DUPFD, 3 + n) for src_fd in extra_fds]
            for idx, tmp_fd in enumerate(staged):
                target = 3 + idx
                os.dup2(tmp_fd, target)
                os.set_inheritable(target, True)
            os.closerange(3 + n, max_close_fd())
            if child_env.get("LISTEN_PID") == "SELF":
                child_env["LISTEN_PID"] = str(os.getpid())
            os.execve(binary, [binary] + args, child_env)
        except BaseException as exc:
            os.write(2, f"preexec failed: {exc}\n".encode())
            os._exit(127)

    for sock in close_in_parent:
        sock.close()
    os.close(out_w)
    os.close(err_w)
    stdout_chunks = []
    stderr_chunks = []
    while True:
        chunk = os.read(out_r, 4096)
        if not chunk:
            break
        stdout_chunks.append(chunk)
    while True:
        chunk = os.read(err_r, 4096)
        if not chunk:
            break
        stderr_chunks.append(chunk)
    os.close(out_r)
    os.close(err_r)
    _, status = os.waitpid(pid, 0)
    code = os.waitstatus_to_exitcode(status)
    out_text = b"".join(stdout_chunks).decode("utf-8", "replace")
    err_text = b"".join(stderr_chunks).decode("utf-8", "replace")
    if code != 0:
        sys.stderr.write(f"child {args} failed ({code}): {err_text}\n")
        sys.exit(code)
    sys.stdout.write(out_text)


def make_tcp_listener(family=socket.AF_INET):
    sock = socket.socket(family, socket.SOCK_STREAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    host = "::1" if family == socket.AF_INET6 else "127.0.0.1"
    sock.bind((host, 0))
    sock.listen(8)
    return sock


# 1. No handover env vars.
run_child(["none"], {})

# 2. Wrong LISTEN_PID (PID 1 does not match child).
run_child(["wrong_pid"], {"LISTEN_PID": "1", "LISTEN_FDS": "1"})

# 3. LISTEN_FDS=0 returns empty and clears all handover env vars.
run_child(
    ["fds_zero"],
    {"LISTEN_PID": "SELF", "LISTEN_FDS": "0", "LISTEN_FDNAMES": "unused"},
)

# 4. Malformed and negative LISTEN_FDS return InvalidInput and clear env vars.
run_child(
    ["fds_bad", "abc"],
    {"LISTEN_PID": "SELF", "LISTEN_FDS": "abc", "LISTEN_FDNAMES": "x"},
)
run_child(
    ["fds_bad", "-1"],
    {"LISTEN_PID": "SELF", "LISTEN_FDS": "-1", "LISTEN_FDNAMES": "x"},
)

# 5. Real Unix (fd 3) + IPv4 TCP (fd 4) + IPv6 TCP (fd 5) listening sockets.
with tempfile.TemporaryDirectory(prefix="jet-inherit-") as tmp:
    unix_path = os.path.join(tmp, "ipc.sock")
    unix_sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    unix_sock.bind(unix_path)
    unix_sock.listen(8)
    tcp4_sock = make_tcp_listener(socket.AF_INET)
    tcp6_sock = make_tcp_listener(socket.AF_INET6)
    try:
        run_child(
            ["handover", unix_path],
            {"LISTEN_PID": "SELF", "LISTEN_FDS": "3", "LISTEN_FDNAMES": "ipc:http:ipv6"},
            extra_fds=(unix_sock.fileno(), tcp4_sock.fileno(), tcp6_sock.fileno()),
        )
    finally:
        unix_sock.close()
        tcp4_sock.close()
        tcp6_sock.close()

# 6. Unset and partial/empty LISTEN_FDNAMES map missing/empty slots to None.
s0 = make_tcp_listener()
s1 = make_tcp_listener()
s2 = make_tcp_listener()
try:
    run_child(
        ["names", "unset"],
        {"LISTEN_PID": "SELF", "LISTEN_FDS": "2"},
        extra_fds=(s0.fileno(), s1.fileno()),
    )
    run_child(
        ["names", "partial"],
        {"LISTEN_PID": "SELF", "LISTEN_FDS": "3", "LISTEN_FDNAMES": ":mid"},
        extra_fds=(s0.fileno(), s1.fileno(), s2.fileno()),
    )
finally:
    s0.close()
    s1.close()
    s2.close()

# 7. Non-listening pipe fd at position 0.
r_fd, w_fd = os.pipe()
try:
    run_child(
        ["invalid", "pipe", "0"],
        {"LISTEN_PID": "SELF", "LISTEN_FDS": "1", "LISTEN_FDNAMES": "bad"},
        extra_fds=(r_fd,),
    )
finally:
    os.close(r_fd)
    os.close(w_fd)

# 8. Bound-but-not-listening TCP socket (SO_ACCEPTCONN == 0).
bound_tcp = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
bound_tcp.bind(("127.0.0.1", 0))
try:
    run_child(
        ["invalid", "bound_tcp", "0"],
        {"LISTEN_PID": "SELF", "LISTEN_FDS": "1", "LISTEN_FDNAMES": "bound"},
        extra_fds=(bound_tcp.fileno(),),
    )
finally:
    bound_tcp.close()

# 9. Bound-but-not-listening Unix stream socket (SO_ACCEPTCONN == 0).
with tempfile.TemporaryDirectory(prefix="jet-bound-unix-") as tmp:
    bound_unix = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    bound_unix.bind(os.path.join(tmp, "bound.sock"))
    try:
        run_child(
            ["invalid", "bound_unix", "0"],
            {"LISTEN_PID": "SELF", "LISTEN_FDS": "1", "LISTEN_FDNAMES": "bound"},
            extra_fds=(bound_unix.fileno(),),
        )
    finally:
        bound_unix.close()

# 10. Non-stream socket (UDP SOCK_DGRAM).
udp_sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
udp_sock.bind(("127.0.0.1", 0))
try:
    run_child(
        ["invalid", "udp", "0"],
        {"LISTEN_PID": "SELF", "LISTEN_FDS": "1", "LISTEN_FDNAMES": "udp"},
        extra_fds=(udp_sock.fileno(),),
    )
finally:
    udp_sock.close()

# 11. Partial failure (fd 3 valid TCP listener, fd 4 pipe): both fds closed.
pf_tcp = make_tcp_listener()
pf_addr = f"127.0.0.1:{pf_tcp.getsockname()[1]}"
r_fd, w_fd = os.pipe()
try:
    run_child(
        ["partial", "first_valid", "1", pf_addr],
        {"LISTEN_PID": "SELF", "LISTEN_FDS": "2", "LISTEN_FDNAMES": "ok:bad"},
        extra_fds=(pf_tcp.fileno(), r_fd),
        close_in_parent=(pf_tcp,),
    )
finally:
    pf_tcp.close()
    os.close(r_fd)
    os.close(w_fd)

# 12. Partial failure (fd 3 pipe, fd 4 valid TCP listener): both fds closed.
pf_tcp2 = make_tcp_listener()
pf_addr2 = f"127.0.0.1:{pf_tcp2.getsockname()[1]}"
r_fd, w_fd = os.pipe()
try:
    run_child(
        ["partial", "first_invalid", "0", pf_addr2],
        {"LISTEN_PID": "SELF", "LISTEN_FDS": "2", "LISTEN_FDNAMES": "bad:ok"},
        extra_fds=(r_fd, pf_tcp2.fileno()),
        close_in_parent=(pf_tcp2,),
    )
finally:
    pf_tcp2.close()
    os.close(r_fd)
    os.close(w_fd)
