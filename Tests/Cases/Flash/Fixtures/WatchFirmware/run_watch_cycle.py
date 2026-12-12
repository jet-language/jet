# Drives one full `jet flash --watch` edit cycle against `board.virt_aarch64`
# running under QEMU:
#   1. Starts `jet flash --watch --target board.virt_aarch64 --threads 1 main.jet`.
#   2. Waits for the initial firmware UART line ("uart: watch cycle v1").
#   3. Edits `main.jet` to print "uart: watch cycle v2".
#   4. Waits for the updated UART line after rebuild and reflash.
#   5. Sends SIGTERM and verifies a clean exit (status 0) and two receipts.
import glob, json, os, select, signal, subprocess, sys, time

def read_until(proc, needle, timeout_s, out_buf, err_buf):
    deadline = time.monotonic() + timeout_s
    fds = [proc.stdout.fileno(), proc.stderr.fileno()]
    while time.monotonic() < deadline:
        if needle in "".join(out_buf):
            return True
        if proc.poll() is not None:
            # Drain remaining output after unexpected early exit.
            out_buf.append(proc.stdout.read().decode("utf-8", "replace"))
            err_buf.append(proc.stderr.read().decode("utf-8", "replace"))
            return needle in "".join(out_buf)
        ready, _, _ = select.select(fds, [], [], 0.1)
        for fd in ready:
            chunk = os.read(fd, 4096).decode("utf-8", "replace")
            if not chunk:
                continue
            if fd == proc.stdout.fileno():
                out_buf.append(chunk)
            else:
                err_buf.append(chunk)
    return needle in "".join(out_buf)

def main():
    cmd = ["jet", "flash", "--watch", "--target", "board.virt_aarch64", "main.jet"]
    proc = subprocess.Popen(cmd, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    out_buf = []
    err_buf = []
    try:
        if not read_until(proc, "uart: watch cycle v1", 60.0, out_buf, err_buf):
            sys.stderr.write("timed out waiting for v1 UART output\n")
            sys.stderr.write("STDOUT:\n" + "".join(out_buf) + "\n")
            sys.stderr.write("STDERR:\n" + "".join(err_buf) + "\n")
            proc.kill()
            proc.wait()
            sys.exit(1)

        with open("main.jet", "r", encoding="utf-8") as f:
            src = f.read()
        updated = src.replace("uart: watch cycle v1", "uart: watch cycle v2")
        assert updated != src, "source edit did not change main.jet"
        with open("main.jet", "w", encoding="utf-8") as f:
            f.write(updated)
            f.flush()
            os.fsync(f.fileno())

        if not read_until(proc, "uart: watch cycle v2", 60.0, out_buf, err_buf):
            sys.stderr.write("timed out waiting for v2 UART output after edit\n")
            sys.stderr.write("STDOUT:\n" + "".join(out_buf) + "\n")
            sys.stderr.write("STDERR:\n" + "".join(err_buf) + "\n")
            proc.kill()
            proc.wait()
            sys.exit(1)

        # Allow the second QEMU run's PSCI shutdown and receipt write to settle.
        deadline = time.monotonic() + 5.0
        while time.monotonic() < deadline:
            if len(glob.glob(".jet/flash/receipts/*.json")) >= 2:
                break
            time.sleep(0.05)

        proc.send_signal(signal.SIGTERM)
        try:
            rest_out, rest_err = proc.communicate(timeout=15.0)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait()
            sys.exit("jet flash --watch did not stop cleanly on SIGTERM")
        out_buf.append(rest_out.decode("utf-8", "replace"))
        err_buf.append(rest_err.decode("utf-8", "replace"))
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait()

    stdout_text = "".join(out_buf)
    stderr_text = "".join(err_buf)
    if proc.returncode != 0:
        sys.stderr.write("expected exit 0 on SIGTERM, got %d\n" % proc.returncode)
        sys.stderr.write("STDOUT:\n" + stdout_text + "\n")
        sys.stderr.write("STDERR:\n" + stderr_text + "\n")
        sys.exit(1)
    if "jet flash: change detected, rebuilding for board.virt_aarch64" not in stderr_text:
        sys.stderr.write("missing rebuild notice on stderr:\n" + stderr_text + "\n")
        sys.exit(1)
    if "jet flash: stopped watching board.virt_aarch64" not in stderr_text:
        sys.stderr.write("missing clean stop notice on stderr:\n" + stderr_text + "\n")
        sys.exit(1)

    receipts = sorted(glob.glob(".jet/flash/receipts/*.json"))
    digests = set()
    for path in receipts:
        with open(path, "r", encoding="utf-8") as f:
            data = json.load(f)
        if data.get("board") == "board.virt_aarch64" and data.get("ok"):
            digests.add(data.get("image_sha256"))
    if len(digests) < 2:
        sys.stderr.write("expected at least 2 distinct image digests in receipts, found %d\n" % len(digests))
        sys.exit(1)

    print("watch cycle ok: v1 -> v2, stopped cleanly on SIGTERM (exit 0), receipts=%d" % len(digests))

if __name__ == "__main__":
    main()
