# Linux descriptor and mapping differential — 2026-12-16

Host: Linux 7.2.8-cachyos, x86-64. Compiler identity:
`jet@a0.0.47#ec726fdb8ff27d512febeefd4ad976ccebc85a06680d0ff30552ed8c3d8c97ce`.

```text
jet test Compiler --profile cases --filter OSNative/fd_model_differential
PASS    Tests/Cases/OSNative/fd_model_differential.case
```

The case requires exit 0, empty stderr and exactly this stdout from the
`-O1` executable with argument `1000000`:

```text
seed 424242: 1000000 sequences, zero divergences
```

The test composes the transition functions from `LeafLedger.jet` with the
Linux leaves and a single-threaded driver, not a mock kernel. One draw of
the wrapping 64-bit generator selects a **whole sequence**, not one call:
create a pipe, duplicate a descriptor with a varying lower bound, choose
which copy to retire, probe with `F_GETFD`, map one to four pages, transfer
one byte through the surviving descriptor into the mapping, verify its value
and EOF, unmap and probe with `mprotect`, and retire the survivor. Repeated
close must report `EBADF`; `mprotect` after unmap must report `ENOMEM`.
The driver checks rejected writes in the model, not by writing past a live
mapping. It checks the owned-descriptor count after each sequence.

SHA-256 inputs for the passing case:

- `Compiler/JetRuntime/Source/LeafLedger.jet`: `f0b225951efa14cd1842a77ffedacdc2b1b673f03fe3dd7a8574dbead3fe2ba6`
- `Tests/Cases/OSNative/FdModelDifferential.fixture/driver`: `527789980f8485311c7f9c94428bc23780884f219dbb4ea537890884da92e123`

A separate standalone run against the proposed sparse ledger also printed
that result after checking large descriptor and mapping-table boundaries.
The cases command passed twice. One intervening attempt hit a build
memory limit before executing the driver. The registered route
above is a cases test, not a `Compiler/JetRuntime` package test. This is
not evidence of concurrent correctness, exhaustive syscall coverage, or
integration of the proposed runtime changes into a compiler build.
