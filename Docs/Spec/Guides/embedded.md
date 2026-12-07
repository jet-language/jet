# Embedded systems

Jet can compile one source model for hosted, browser, WASI, and embedded target
machines. This guide is for firmware and systems engineers choosing a target,
inspecting its machine contract, and embedding a generated library. The
executable definitions are in
[`Compiler/JetDriver/Source/Driver`](../../../Compiler/JetDriver/Source/Driver/),
[`TargetMachine.jet`](../../../Compiler/JetFoundation/Source/Target/TargetMachine.jet),
and the cases under
[`Tests/Cases/TargetMachines`](../../../Tests/Cases/TargetMachines/).

## Choose a target machine

A target machine is a named platform contract, not just a CPU triple. The
built-in names are:

| Machine | Intended boundary |
| --- | --- |
| `hosted` | Native process with the host runtime and operating-system services. |
| `board.sensor_v1` | Cortex-M4-style firmware using the `thumbv7em-none-eabihf` boundary. |
| `board.virt_aarch64` | AArch64 bare-metal firmware using the `aarch64-unknown-none` boundary. |
| `wasm.browser` | Browser WebAssembly plus the generated JavaScript boundary. |
| `wasm.wasi` | WebAssembly with WASI imports. |
| `wasm.no-os` | WebAssembly without an operating-system import surface. |

Inspect the machine dossier before selecting a board profile. With no name,
`jet inspect target` lists every declared machine:

```sh
jet inspect target
jet inspect target board.sensor_v1
jet inspect target board.virt_aarch64 --json
```

The dossier describes the target triple, runtime providers, linker and runner
expectations, and available capabilities. A raw triple is not a substitute for
a target-machine descriptor: it can select code generation while leaving the
board's provider and execution contract unspecified.

## Firmware artifacts and boundaries

A board build is an AOT artifact. The firmware boundary must provide the
runtime services named by the package and must use the linker/sysroot selected
for the target machine. The sensor profile maps to an MPS2 AN386/Cortex-M4
QEMU model; the virtual AArch64 profile maps to the `virt`/Cortex-A57 model.
Those mappings are target-machine facts, not a promise that every board can run
on every host.

Use the target machine at build time rather than smuggling board behavior into
source conditionals:

```sh
jet build --target board.sensor_v1 path/to/firmware.jet
jet build --target board.virt_aarch64 path/to/firmware.jet
```

A no-OS profile has no host filesystem, process, or network fallback. A call
that needs a service the machine lacks is refused where it is written, at
`jet check --target <machine>` and again at `jet build`, before any image is
made. A `core.files.read` call checked for `board.sensor_v1` is refused at the
call with E3301: "`files.read` is not available on a no-OS target." A
`mem.volatile_read` or `mem.volatile_write` through a pointer made from a
literal address (`mem.Ptr<T>.from_addr(0x40000100)`) is held to the machine's
MMIO facts at the same point: an address outside every declared MMIO region,
or an access with no `#Unsafe` reason, is E3313. The cases
in [`Tests/Cases/TargetMachines`](../../../Tests/Cases/TargetMachines/)
exercise machine selection, these refusals, MMIO regions, fixed allocators and
the board scheduler.

## QEMU and inspection

QEMU is a runner for the machine profiles that define one; it is not the
source of the target definition. The sensor profile uses `mps2-an386` with a
Cortex-M4 CPU, while the AArch64 virtual profile uses `virt` with a
Cortex-A57 CPU. Keep the machine name in the build and dossier command so the
same target contract is visible in logs and receipts.

When diagnosing a target, inspect in this order:

1. the target-machine dossier;
2. the generated artifact and linker inputs;
3. the provider/capability diagnostics;
4. the QEMU model, if the machine defines one.

This order distinguishes a source or capability error from a runner that is
simply unavailable on the development host.

## Flashing a board

`jet flash` programs a firmware ELF onto a board through a programmer that the
board's target machine declares: an emulator such as QEMU, `probe-rs`, or
OpenOCD. `--adapter` picks one of them.

```sh
jet flash --target board.virt_aarch64 --image path/to/firmware.elf
```

Before running any programmer, `jet flash` prints where each section of the
image goes and how much of each flash and RAM region the image uses. An image
that needs more than a region holds is refused with E3316. If no declared
programmer is on PATH, or `probe-rs` sees no attached probe, the command fails
with E3315 and lists each programmer it looked for. Every programming attempt,
whether it succeeds or fails, writes a receipt under `.jet/flash/receipts`.
The receipt is named by its own sha256 and records the image's sha256 and
size, the programmer and each command it ran, and the programmer's exit
status. A programmer that fails is reported with E3317.

This `jet` does not build board images yet, so `--image` is required, and
`jet flash --watch` is not available.

## Native Library embedding

The `Library` backend is the boundary for embedding Jet code in a host
application. It emits the selected native library artifacts and, when the
backend requests them, a C-compatible header and bindings. Export only values
supported by the native ABI: scalar integers/floats, booleans, and the
explicitly supported string/handle forms. Rich Jet values must cross through a
serialized or host-owned representation rather than an accidental Rust or
Jet layout.

A file exposes a C entry point by marking the function `#Export(c)`. Save this
as `pulse.jet`:

```jet
#Export(c)
on_tick: fn(dt: Int) -> Int {
    dt + 1
}
```

`jet build --lib pulse.jet` writes two files to `.jet/build`: the static
archive `libpulse.a`, which holds the exports and the Jet runtime they call,
and the generated header `pulse.h`, which declares each export with C linkage
(`int64_t on_tick(int64_t p0);`). The library is named after the package's
`Library` output `name:`, else the file's stem. A C host includes the header
and links the archive; it writes no declaration of its own:

```c
#include "pulse.h"
#include <stdio.h>

int main(void) {
    printf("%lld\n", (long long)on_tick(41));
    return 0;
}
```

Build and run the host with the pinned C toolchain; it prints `42`:

```sh
jet cc -std=c11 -I .jet/build host.c .jet/build/libpulse.a -o host -ldl -lpthread -lm
./host
```

The host owns initialization, calls, and shutdown. It must not call an exported
function after unloading its library or while an owned buffer/handle is still
in use. The generated header and library set are the ABI record; the source
signature alone is not a license to reinterpret an opaque value.

A Jet program loads the same export surface at run time as a sandbox Component
through `core.plugin`, with an explicit grant:

```jet
use plugin: core.plugin

policy: Authority.from_rights(["FS.Read(\"repo\")"])
library: plugin.load("build/library.wasm", policy)
tick: library.on_tick(41) ?? panic("on_tick failed")
```

The grant is explicit. A loaded library does not acquire arbitrary filesystem
or process access merely because the host has loaded it. The guarantees a host
relies on (initialization, threads, re-entry, signals, panics and repeated
loads) are the embedding contract in
[architecture](../architecture.md#jet-as-guest-embedding-contract).

## Browser and sandbox targets

`wasm.browser`, `wasm.wasi`, and `wasm.no-os` are separate target-machine
choices. Browser partitioning and JavaScript/Wasm ABI rules are documented in
[`web-backend-wasm.md`](../Reference/web-backend-wasm.md). A browser artifact is not an
embedded board image, and a no-OS artifact must not assume WASI or browser
imports.

## Reproducible target selection

Record the target machine, package lock, compiler identity, and linker/sysroot
inputs with the artifact. Do not infer a board from the host operating system,
and do not use a host `PATH` compiler as an undeclared replacement for a
machine's configured toolchain. The target-machine source and tests are the
executable truth when this page and a local wrapper disagree.
