# Checks the one receipt `jet flash` wrote for <image>: it is named by its
# own sha256, binds the image's sha256 and size, and records the programmer
# invocation the board's target machine facts spell, with the programmer's
# exit status (0 unless given).
#
#   python3 check_receipt.py <image> [status]
import glob, hashlib, json, os, sys

image = sys.argv[1]
status = int(sys.argv[2]) if len(sys.argv) > 2 else 0
data = open(image, "rb").read()
paths = glob.glob(".jet/flash/receipts/*.json")
if len(paths) != 1:
    sys.exit("expected one receipt, found %d" % len(paths))
body = open(paths[0], "rb").read()
if hashlib.sha256(body).hexdigest() + ".json" != os.path.basename(paths[0]):
    sys.exit("the receipt is not named by its sha256")
receipt = json.loads(body)
invocation = ["qemu-system-aarch64", "-machine", "virt", "-cpu", "cortex-a57", "-display", "none",
              "-monitor", "none", "-serial", "stdio", "-kernel", image]
expected = {
    "board": "board.virt_aarch64",
    "triple": "aarch64-unknown-none",
    "image": image,
    "image_sha256": hashlib.sha256(data).hexdigest(),
    "image_bytes": len(data),
    "adapter": "emulator",
    "invocations": [invocation],
    "exit_code": status,
    "signal": None,
    "ok": status == 0,
}
for key, value in expected.items():
    if receipt.get(key) != value:
        sys.exit("receipt %s is %r, not %r" % (key, receipt.get(key), value))
if os.path.basename(receipt.get("programmer", "")) != "qemu-system-aarch64":
    sys.exit("receipt programmer is %r" % receipt.get("programmer"))
print("receipt binds %s to %s, status %d" % (image, " ".join(invocation), status))
