# Runtime OS edge: adversarial review, 2026-12-16

**Verdict: reject a public claim of formal verification.** The differential
and register experiments provide evidence about particular executions on
Linux x86-64. Neither a passing corpus nor the presence of a contract row
implies a theorem about the deployed runtime. This review distinguishes the
checkout from the proposed shared changes, which were not linked into the
compiler used for these experiments.

## Which boundary did the tests cross?

The numbered rows are in `Compiler/JetBackend/Source/OS/LinuxX64Leaves.jet`;
`LinuxX64Syscalls.jet` supplies integer constants to the runtime. The actual
assembly and direct wrappers are in `Linux.jet` in that same directory.
Counting `host_sys_` wrappers alone misses uncounted allocation, signal,
thread startup, secondary calls from assembly, and forwarded calls. There
are eight lines containing just `syscall` in seven functions, including two
in `os_clone_i64`. Neither a vDSO call nor a libc thread creation crosses
this boundary at such an instruction. A table row for a traced or refused
operation also need not denote an executable wrapper.

`Tests/Cases/OSNative/leaf_registers.case` compiled 161 direct bodies at
O0, O1 and O2. It replaced the common bridge's kernel entry with a register
capture and compared the number and six argument slots, including the
fourth argument in r10, against the table. A permutation of distinct small
values changes the packed result. High bits can collide under shift/OR;
this is not an injective encoding of seven arbitrary machine words. Nor
is the instrumented image the shipped image. The proposed structural guard
checks identity forwarding and zero padding independently. It cannot see
register allocation, clobbers of rcx/r11, stack alignment, a clone child's
return path, signal return, or an instruction emitted outside the bridge.
A decoder of the real image and a check tying it to the deployed pack are
necessary for that stronger conclusion.

## What would a certificate have to say?

An argument tagged `Address` does not imply live readable storage. Even an
`Out` followed by a `Length` does not specify the length's unit, whether
null is allowed at zero, the effect of a short result, or the lifetime of
nested buffers. For `ioctl`, the request changes the frame. For `recvmsg`,
the frame includes the iovec array, each target, name, ancillary capacity,
flags and possibly newly owned descriptors. A proof about one contiguous
buffer cannot be reused for either operation. A valid precondition must
also identify which thread may close, unmap or mutate the resource while
the kernel has it. Linux descriptor numbers are reusable, not capabilities.

Check `offset <= size` before `count <= size - offset`, reject negative
lengths, and justify the base and provenance separately. A check on
`offset + count` after wrapping does not establish the bound. Similarly,
a model over mathematical integers does not prove fixed-width address or
size calculations. `ProveObligations.jet` rejects fixed-width arithmetic
with `machine_overflow` in relevant paths. Source-text equality is not a
JetIR proof, and a digest alone is not a certificate. A sound build gate
must reject missing or stale proofs, bind body, contract and verifier
semantics, and independently replay the obligations. No such gate was
demonstrated here. The proposed site count covers lexical spellings in
`sources.list`; comments, alternative spellings and compensating deletions
limit it. A foreign-declaration inventory for one entry point cannot prove
absence of a foreign edge in another image.

## Breaking ownership and error assumptions

The [million-sequence receipt](../Receipts/os-edge-fd-model.md) exercises
reuse, EOF, invalid descriptors and unmapped pages. It assumes no other
thread recycles the tested number or remaps the address between a mutation
and its probe. It does not cover concurrent close, fork, descriptor passing,
replacement via duplication, overlapping mappings, or partial unmap.
`munmap` can succeed on a hole, so the driver probes with `mprotect`.

The original fixed capacities let large descriptors and excess mappings
escape tracking. The proposed sparse pages remove those cutoffs, not the
assumption that metadata allocation succeeds. The proposed handle hooks
publish ownership before exposing a pin and retire it after pins drain but
before the kernel can reuse the resource. That ordering assumes retirement
actually succeeds; an injected pre-call failure can violate it. An unknown
fd is not the same as a closed fd. A check on the handle path cannot cover
raw callers, aliases inherited at startup, or arbitrary signal handlers;
acquiring a ledger lock from an interrupt of its holder could deadlock.
The six stop probes exercise direct ledger calls, not complete mediation.

Returning an error before the call is valid only for an error with no
side effect. It cannot simulate a partial transfer, or Linux releasing a
descriptor despite reporting a close error. The proposed truncation test
sends a real descriptor and removes control capacity before receipt, so
Linux must dispose of the undisclosed right. Setting a flag after normal
receipt would leak it. The test assumes a live, writable, exclusive x86-64
`msghdr`. EINTR, EAGAIN, ENOMEM and EMSGSIZE examples do not constitute
branch coverage: 163 of the 175 rows in `LINUX_X64_LEAVES` had empty
`errnos` lists.

## Transport and scheduler counterexamples

The hostile-compositor test reached `u32_at` on an empty body. A future
surface opcode need not carry the fields of a known event; conversely a
keyboard enter requires its serial, surface and array length. The proposed
change distinguishes those cases. The seed compiler stopped in
`sema_comptime_walk_checks` while compiling the patched Wayland test at O1;
that is not a passing 20,000-round run. The XKB case's 1,601 inputs include
mutations, token soups and random bytes. The native child exceeded its
120-second budget and was stopped. An instrumented O1 run reached input
311, past all the keymap mutations and into the token soups. That shows
progress, not termination over the whole budget or arbitrary input.

With 32 requested carriers and 8 MiB of extra address space, the filtered
refusal case passed and a separate 20 paired O0/O2 executions passed. The
39th O0 execution in a subsequent stress loop died by SIGABRT with
`memory allocation of 1008 bytes failed`. Counting a failed join as zero
can hide a lost job, but correcting the assertion cannot repair this abort.
`Scheduler.jet` serializes handle publication and rolls back a refused
start. In `Thread.jet`, however, a tentative stack and a temporary
`PROT_NONE` headroom mapping count against the *whole process's* limit.
An allocator on another thread can exhaust its retries before the probe is
unmapped. The proposed gate covers the tentative native mapping through
rollback, and retries a failed heap mmap under the same gate. Fork takes
that lock last and releases it first; libc creation runs outside it.
This removes that particular interleaving, not real exhaustion, contention
from other mappings, or every possible cause of the observed abort. A
standalone success/ENOMEM check does not replace repeated loaded runs of a
compiler containing the change.

A scoped search of `README.md`, `Docs/Spec` and `Docs/Guide` for explicit
claims of a proven OS edge or formally verified runtime syscalls found no
match. That is not a history-wide publication audit. The observed failures
and unchecked boundaries preclude sign-off regardless of wording.

## Counterexamples to over-reading the extended checks

The added frame rows in `LeafCheck.jet` describe all 175 table entries,
including non-wrapper rows. The pack-side `AuditLeaf.jet` checker tests
order, slot roles and dependent extents, and pins the reviewed frame text.
For a direct straight-line JetIR body it substitutes distinct symbolic
words, permits exactly the specified kernel transition and requires the
fresh result unchanged on return. It also partitions the signal action
and segment-base adapters by their selector values and checks the two
dynamic forwarding paths for identity, not authorization. This excludes
extra wrapper effects on the checked paths. It does **not** establish
caller provenance, decode every request-specific buffer, or prove the
kernel's transition. The assembly check compares seven byte templates and
their input bindings before final selection, not the linked image. The
separate build-hook patch replays the checker and writes a receipt during
runtime lowering; neither an unapplied hook nor a sidecar alone enforces
anything in a deployed compiler.

The register fixture adds stack captures for writev, both signal adapters,
both arch_prctl modes and the parent side of clone. The clone child exit
and signal return have closed source-sequence checks, **not** execution
coverage. The fault fixture sweeps errno 1 through 4095 at the scheduler
and at each counted wrapper, substituting a failing sentinel for actual
kernel entry in the latter sweep. It observes floor stop requests rather
than terminating. A separate real datagram exercises truncated control.
This does not exercise every uncounted caller's recovery policy. Similarly,
128 seeded split reads and six bounded keymap mutations sample both parsers;
they do not prove termination for arbitrary input.

Reproduction on a rebuilt compiler with the shared hook integrated (the
filters must select real tests; empty selections are not evidence):

```sh
jet audit foreign
jet test Tests/Guards --filter runtime_leaf_contracts_complete
jet test Tests/Guards --filter unsafe_site_ratchet
jet test Compiler/JetCLI --filter leaf_contract_proofs
jet test Compiler/JetRuntime --filter syscall_table_matches
jet test Compiler --profile cases --filter OSNative/leaf_registers
jet test Compiler --profile cases --filter OSNative/leaf_fault_injection
jet test Compiler --profile cases --filter OSNative/fd_model_differential
jet test Compiler --profile cases --filter CheckedAlloc/fd_ledger_
jet test Core/UI/Wayland.jet --filter wayland_xkb_fuzz
jet test Compiler --profile cases --filter FiberLiveness/a_refused_carrier_thread_leaves_the_pool_at_the_carriers_it_has
```

Run the last case twenty consecutive times under suite load. Independently
mutate an argument, result, assembly binding, byte and contract, one per
pack build; require refusal before emission, then compare the clean receipt
to the actual emitted inventory. Root foreign audit selects the compiler
entry when the checkout itself is not a package. It is not a whole-tree
foreign inventory or a substitute for replay. The rejection above stands.
