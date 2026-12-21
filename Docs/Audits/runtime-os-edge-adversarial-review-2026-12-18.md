# Runtime OS edge: adversarial review, 2026-12-18

## Verdict

**Reject public sign-off.** At `5fecd96e5c9` there is a meaningful, narrow
argument for word preservation in selected Linux x86-64 wrappers. It ends at
an assumed transition. A wrapper can faithfully pass a dangling pointer, the
wrong mount flags or a descriptor that has changed owners. None of those
failures requires a defect in the symbolic replay.

This review inspected source, compared inventories and recomputed hashes.
It did not build a compiler, execute RuntimePack or run Jet tests. Test
expectations below are not results. Even passing every execution described
below would not discharge the uncovered contracts or remove the trusted
kernel, compiler and caller assumptions.

## Which boundary did the table cover?

I independently joined `Compiler/JetBackend/Source/OS/LinuxX64Leaves.jet`
against `LinuxX64Syscalls.jet`, `LinuxX64SyscallNames.jet` and the `// leaf`
lines in `Compiler/JetRuntime/Source/LeafCheck.jet`. All 175 names matched
at their numbered slots, with matching constants, one-based injection IDs,
frame order and arities. All 42 reissue rows had at most five arguments.
This is internal agreement, not comparison with Linux.

**Provenance failed a simpler check.** Both generated headers identify
Linux v6.18.7 `unistd_64.h` and give `f0784442…` as the leaves SHA-256.
`sha256sum` gave `54da206f…` for the reviewed input. The former matches
`2b4c5365f2b`; the diff changes four authority labels from `Time.Read` to
`Time`, not syscall numbers. `Tools/Release/LinuxSyscallTable.jet:419,479,525-540`
embeds the input hash and compares whole files. Even identical numbers cannot
make those headers current. Regenerate from the independently authenticated
header, verify its recorded hash, and require `--check` on both outputs.
The generator's common/64 table or header lookup checks numbering, not C
layouts, argument direction, actual kernel support or fallback semantics.
Review those against the target ABI and exercise the 5.14 floor and optional
refusals separately. Availability is not an error specification: 163 rows
have empty `errnos` lists.

`Tests/Guards/runtime_leaf_contracts_complete.jet:17-114` checks spelling,
optional error arms, literal forwarding and padding, including the zero third
argument of `getcpu`. I counted 161 direct wrapper lines in `Linux.jet` and
147 `row: host_sys_count` sites in `HostSyscalls.jet`. All 147 blocks contain
the corresponding before/enter/leave names. Substring presence cannot show
that checks dominate entry or that all returns are mediated. Require a
call-path inventory from the actual linked closure, including bypasses such
as the vDSO clock in `Sync.jet` and libc thread creation in `Thread.jet`.
Give those paths their own ABI and lifetime evidence, not a syscall count.

## What the checker can reject

`Compiler/JetCLI/Source/CLI/AuditLeaf.jet:11-167,246-354` checks frame tags
and dependent length references. On well-formed JetIR it tracks distinct
argument words, literals, dead slots and a fresh result. Direct paths must
call the specified bridge once with the right number, original arguments
and zero padding, then return that result unchanged, including negative
values. An extra store, argument swap or invented success fails this replay.
Adapters partition signal actions on `SIG_ERR` and segment-base operations
on `GET_FS`, `GET_GS` and the remainder. The expected set is **156 direct
bodies, six adapters and seven assembly templates**, not 175 direct proofs:
14 rows are classified indirect and five direct wrappers unlinked (`brk`,
`dup3`, `personality`, `ptrace`, `signalfd4`). Check those exclusions against
reachability on every build, not just agreement between two exclusion lists.

A postcondition name is not an executed postcondition. `recvmsg`'s `b:msg`
does not establish the validity of the header, nested vectors, ancillary
capacity or lifetime of received rights. `ioctl`'s `b:request` does not decode
the request. Even the checked ledger reads caller memory while walking
control messages. Require caller evidence for provenance, access, alignment,
initialization, exclusive writes and lifetime through completion; check
`offset <= size` then `length <= size - offset` and bound count products
before forming addresses. Validate request-specific and nested layouts or
explicitly exclude them from any theorem.

`Linux.jet:1300-1322` moves the number to `rax` and arguments to `rdi`,
`rsi`, `rdx`, `r10`, `r8`, `r9`. Template matching pins IR bytes, register
bindings and result location. It trusts syscall metadata, the assembler,
`rcx`/`r11` and memory-clobber handling, stack discipline, callee-saved
registers and Linux's return convention. For example, the mask helper at
3033-3062 pops the old mask into `rax`, replacing kernel status. Its caller
assumes success; a denied call is not an ordinary preserved errno. Test
refusal and require an explicit success guarantee or separate error path.
`OSNative/leaf_registers.case` substitutes register captures for kernel
entry. Run its 161 direct and six special probes at O0/O1/O2, then compare
actual linked instructions and live register/stack sentinels, including
clone child exit and signal restoration, not only the instrumented prefix.

`Request.jet:892-935` invokes replay on the runtime `stops` path **before**
optimization; issues block further lowering there. I reproduced the frame
hash `26226a37…` and sorted assembly-record hash `17b61814…` from the source
templates. `Compiler/Toolchain/RuntimePack.jet:634-704,1032-1039,1167-1183`
checks multiplicity and seals exact proofs to the recipe, compiler, object,
pack and, for a full entry, image. It normalizes body hashes after checking
hex syntax. Cache admission is not replay, translation validation or
authentication against a writer able to reseal. Require trusted cache
provenance or fresh replay. Compare cold, runtime-only and full restores;
mutate one argument, result, store, branch, frame, binding or byte at a time
and require rejection before emission. Reject missing/duplicate proofs and
stale checker or artifact substitutions on restore. Verify the optimized
native and comptime paths independently of pre-optimization certificates.

## Forwarding is not authorization

`HostSyscalls.jet:668-716` passes five literals through the shared forwarder:
`mount_setattr` 442, `open_tree` 428, `move_mount` 429, `chroot` 161 and
`capset` 126. None has a row in the 175. `AuditLeaf.jet:215-241,319-336`
restricts runtime callers and traces the selector back through copies and
moves. It does **not** prove the other six words or require all five calls.
Changing the mount attribute size from 32 or the move flags from 68 would
leave the selector check satisfied.

`ProcessSandboxLinux.jet:24-56,164-172,278-303` pins endpoints, restricts the
detached tree before attachment, resets cwd after changing root and clears
capabilities before Landlock and the filter. Early returns after pinning or
cloning can precede local closes. Require full rows and argument proofs for
all five, including empty paths, flags, structure sizes, descriptor ownership
and unsupported-kernel policy. Force each pre-exec failure and verify child
teardown, no execution, no surviving grant and no leaked descriptors.

For dynamic seccomp reissue, `HostSyscalls.jet:45-67` reads the
SIGSYS number and five arguments from fixed signal-frame offsets, substitutes
a cookie in argument six and treats `-4095` as refusal. Admission depends on
`ComptimeServe.jet` and the installed `Image/ComptimeWire.jet` filter, not
word identity. Verify architecture, offsets, both cookie halves, reserved
descriptors, disallowed calls and rejection of six-argument reissue.
Separately, `Image/Loader.jet:2563-2574` forwards trace-page words outside that
runtime caller check. Establish who can write the page and when, test stale
or changing requests, and isolate or validate the trace helper independently.

## Resource lifetimes and checked mode

`OSNative/fd_model_differential.case` splices the pure `LeafLedger.jet`
transitions and `FdModelDifferentialTests.jet` into a single-threaded Jet
driver using real Linux leaves. Seed 424242 varies **whole sequences**:
pipe, duplicate, retire one copy, probe liveness and repeated close, transfer
one byte through a one-to-four-page mapping, check EOF, unmap and probe with
`mprotect` (`ENOMEM`; another `munmap` can succeed on a hole). The highest
fd, 513 mappings and forbidden writes are model checks, not kernel trials.
This tests one family of histories, not independent execution of the hooks.

The [December 16 receipt](../Receipts/os-edge-fd-model.md) identifies ledger
and driver hashes `f0b22595…` and `52778998…`; I measured `f5da3b2a…` and
`5d4ebbed…`. Require the batch O1 case, not a reduced fragment run: exit 0,
empty stderr and `seed 424242: 1000000 sequences, zero divergences` within
120 seconds. Extend the oracle to descriptor reuse, rights transfer, fork,
partial failures and concurrent mapping replacement.

`Alloc.jet:799,3899` enables the shadow ledger and checks exit.
`LeafLedger.jet:300-318,376-567` distinguishes unseen, foreign, owned and
closed descriptors. `F_GETFD` for an unseen number proves liveness only.
On the counted program path, injection precedes retirement and single close
retires before reuse. Successful acquisitions publish pairs, rights or
mappings. `LeafLedger.jet:519-533` rejects fixed replacement and checks
spans or exact map boundaries when invoked. `HostDescriptors.jet` drains
pins and checks shared-write bounds, but retires before runtime unmap and
close. Exit checks owned fds, not every mapping or foreign fd. Compare
kernel resource counts on both successful and failed cleanup.
In particular, a pre-entry injected close failure leaves the descriptor
live; a real late close error can occur after Linux releases the number.
Test both outcomes without blindly retrying a possibly recycled number.

A transition is not necessarily connected. `HostSyscalls.jet:2874-2899,2937-2939`
bypasses the generic hooks for unmap, remap, clone entry and range close;
`writev` has ledger calls but no scheduled fault check. The sandbox range
call only marks close-on-exec. Even if wired for destructive range close,
precheck and commit lock separately: a newly reused foreign fd published
between kernel close and commit could be marked closed. This is a model
counterexample, not an observed production race. Prove exclusion or protect
lifetimes with generations and test the interleaving with barriers. Account
for each bypass at its owning abstraction or route it through checked entry.

There was no tracked `Tests/Cases/CheckedAlloc/` case. The actual O0
`Runtime/fd_ledger_checked_mode_stops.case` drives exported ledger functions
directly and expects exit 70 for R0808–R0813: stale use, double close, raw
close of an owner, out-of-range write, partial/foreign unmap and exit leak.
Require those stops through real callers too, plus the **full `--checked-alloc`
cases and golden sweep** with no unexplained output changes or skips.

## What fault and parser budgets miss

`LeafCheck.jet` and `LeafFaultInjectionTests.jet` schedule errno 1–4095 over
175 IDs. `leaf_fault_injection_matrix` routes to the separate
`OSNative/leaf_fault_injection.case`, which probes 147 counted wrappers
across that range at O0/O1/O2. The fixture substitutes a sentinel for
kernel entry and counts stop requests; its floor expectation shares the
classifier under test. This cannot establish actual R0814 termination or
caller recovery. Require independent floor/fallback expectations, real child
exit checks and evidence for uncounted paths. Serialize rearming or prove
readers cannot mix fields from different schedules.

The fragment checks `EINTR` retry and `EAGAIN` propagation on a nonblocking
pipe, `ENOMEM` on open and the second `pipe2` call, and `EMSGSIZE` without
queuing a datagram. With real `SCM_RIGHTS`, withholding control capacity
must restore it on `EAGAIN`, then deliver byte 42 with `MSG_CTRUNC` and zero
control length on success. Count open fds before and after, test partial
control delivery and short writes, and bound repeated interruptions. A
returned error alone cannot detect leaked rights or duplicated payload.

`Core/UI/Wayland.jet:3497-3563` feeds one to four events in two inbox pieces
for 20,000 rounds plus 128 short rounds. It requires more than 1% each
handled and refused, no complete event left on success, and distinguishes
an empty unknown surface event from a short keyboard enter. Six text mutations
compare only layout or rejection. The separate `UIXkb` case exercises
`Xkb.jet` on 1,601 inputs including token soups, with 64 state questions per
accepted map. Neither proves progress for arbitrary nesting or exercises
hostile keymap-fd mapping through the synthetic inbox. Require both
`wayland_xkb_fuzz` tests and the 120-second XKB child to finish without
skips inside their respective 600-second route limits. Retain failing seeds,
check parser cursor progress and resource bounds, and test split ancillary
fd arrival, truncated files and release on refusal. The [earlier review](runtime-os-edge-review-2026-12-16.md)
recorded an incomplete wire run and an XKB timeout, not passing budgets.

## Unsafe drift and carrier refusal

`Tests/Guards/unsafe_site_ratchet.jet` pins 589 raw promises, nine unsafe
promises, 84 assembly sites, 795 direct crossings and eight syscall lines.
An independent Python `re.ASCII` transcription of its expressions over 292
entries in `Compiler/JetRuntime/sources.list` gave **586, 9, 84, 785, 8**.
I stripped literals, collected declarations and raw duties across units,
then counted calls by name and bare `syscall` lines in the original text.
Resolve the discrepancy with the native guard and a site-by-site diff, not
an automatic baseline update. Separately, `Tools/Agent/UnsafeRatchet.jet`
in `--check` mode compares the exact raw-region baseline and audits Core
proof entries. Run it too; a registered reason does not prove the call.
Even equal totals permit substitution or an indirect call. Compare resolved
site identities too. `jet audit foreign` reports checked declarations,
effects and ELF loader facts for an entry; `AuditForeign.jet:269-283` returns
success after reporting. Inspect the verdict and libraries for each shipped
entry, not just exit status. It does not establish syscall safety.

`Thread.jet:717-852` reserves spawn records and an alternate stack before
clone. Under finite address space, the gate covers tentative stack mapping,
a 1 MiB headroom probe and rejection rollback. `Alloc.jet:240-248` retries
heap `ENOMEM` under that gate; `Fiber.jet:561-592` rechecks the limit and
returns unused reservation. `Scheduler.jet:1578-1604` rolls back a refused
start. This closes a specific transient-pressure window, not exhaustion:
the probe reserves nothing after release and libc creates outside the gate.

**Post-clone counterexample:** `Fault.jet:123-136` unmaps and returns zero
on `sigaltstack` refusal. `Thread.jet:544-552` still starts sampling and
attempts mask restoration without testing zero. Force that failure before
unblocking; require safe refusal or a justified fallback. Exercise disable
failure before unmapping too. Force mapping, guard and clone failures and
verify registry, pool, mask, stack and queued-job accounting on both spawn
paths.

Both `FiberLiveness` refusal cases use `RefusedCarriers`: 32 requested,
8 MiB above current address space after first start. The fault-named case
runs twice per build, not a deterministic injection. A final thread census
cannot identify a refused call. The December 16 review recorded a later O0
abort after 20 successful pairs. Require **20/20 consecutive loaded O0 and
release pairs** on the batch compiler, recording the actual refusal, all 64
joins, total 127, exit 0, empty stderr and no signal or timeout. Preserve
later failures rather than selecting a passing window.

## Public wording and evidence boundary

I searched the tracked tree immediately preceding this review, including
older audits. Exact command:

```sh
git grep -nEi '(runtime[ -]+)?(OS|kernel|syscall)[ -]+(edge|boundary|interface|layer|leaves|wrappers?).{0,80}(prov(en|ed)|verified)|(prov(en|ed)|verified).{0,80}(OS|kernel|syscall)[ -]+(edge|boundary|interface|layer|leaves|wrappers?)|runtime syscalls.{0,50}(proven|verified)' 5fecd96e5c9 -- Docs/ README.md Examples/
```

Exit 0, exactly one line:

```text
5fecd96e5c9:Docs/Audits/runtime-os-edge-review-2026-12-16.md:122:claims of a proven OS edge or formally verified runtime syscalls found no
```

The next line is `match.` This is a negative finding. A second search,
`git grep -iEn 'runtime[ -]OS[ -]edge (has been|is|was) (proven|proved|verified)' 5fecd96e5c9 -- Docs/ README.md Examples/`,
returned exit 1, no output. A broader wording search found only design and
audit references. **No affirmative public claim found** in this snapshot.
Line searches cannot exclude paraphrases, split lines or deleted history.
Recheck the publication diff and earlier revisions before release.

For sign-off, tie each non-skipped receipt to the same source revision,
compiler digest, pack, tier, command, budget and result. Set `JET` explicitly
when running `CompilerSourceRoutes.jet` to prevent fallback to `PATH`.
Re-review the counterexamples against those artifacts and the
remaining explicit trust assumptions before making any public assurance.
