# Design review: proving the runtime OS edge safe (`#6703`)

- **Date:** 2026-12-14
- **Card:** `#6703`, *Prove the runtime OS edge safe: leaf contracts, model checking, fault injection, checked mode* (G4, P2, phase planning; tags I1, safety, runtime). At `743ace5c7a0` the card records all ten criteria as open.
- **Related:** `#6701` (generic leaves and opaque handles; c4 is marked met, c5 is open). The rulings cited are D-UNSAFE-SCOPE1, D-MEMRAW-EFFECT1, D-UNSAFE-OBLIG1, D-CHECKED-BUILD1, D-LEAK-GATE1, D-TESTFAULT1, D-PROVE-SOLVER1, D-WD12, D-HOST-LEAF1, D-FILES-HANDLE-ABI1, D-NET-HANDLE-ABI1 and D-NOPANIC1. No ruling covers seccomp.
- **Audited baseline:** `dev` worktree at `743ace5c7a0`. Every `file:line` below was read in this tree. Numbers marked *counted* come from `git grep`/`awk` over this tree. The syscall-number cross-check was run against `linux-headers-7.1` `include/asm/unistd_64.h`.
- **Method:** read-only source inspection, with no compiler build and no test run. **No claim below was proven by running Jet code.** The behavioral findings (F6–F8) come from inspection, and each one becomes a case that must fail before its fix.
- **Status of this document:** this is the *pre-build* design review that AGENTS.md "Design review before build" requires. It does **not** satisfy c9. c9 needs a second dated review that attacks the delivered proof records, ledger and receipts before anything is publicly called "proven".

---

## Verdict (summary; binding detail in §5)

**CONDITIONAL PASS: build in the stages of §5.2, after ballots B1–B3. Do not build the card as written.**

The card asks for six things: contracts, a number table, a model, a checked mode, a solver proof and fault injection. Built separately, they would be six mechanisms. They collapse into **one leaf table, one zero-cost hook at the single `syscall` door, and one pure fd/mapping model**:

- The table is the one syscall table `#6976` adds (`Compiler/JetBackend/Source/OS/LinuxSyscalls.jet`, hand-written and guard-checked; see §3.1). This card extends its rows with arity, argument roles (the frame), documented errno sets and injection class, so one table is the source of truth for numbers and contracts alike. It drives c1, c2, c5 and c7.
- The hook carries both fault injection (c7) and the checked-mode ledger (c4). It costs one load when off, using the same pattern as `fault_check_code`.
- The model is both the ledger (c4) and the oracle for the kernel differential (c3).
- The existing Presburger solver, extended with fixed-width side obligations, proves the arithmetic half of each contract (c6). It does not prove the liveness half: Presburger cannot express "this buffer is live". Liveness is assumed in the proof record and checked by the ledger in the `--checked-alloc` build.

The live tree has defects that block any honest "proven" claim:

1. **Safe Core can close any descriptor number (F6).** `Core/Net/Net.jet:2107-2111` `close_inherited_range` calls the raw import `sys_rt.close_fd` with no `#Unsafe` region, over a count read from `LISTEN_FDS` (up to 1,048,576, `:2150`). Separately, `unix_listener_adopt`/`tcp_listener_adopt` take raw `fd: Int` (`Compiler/JetRuntime/Source/Public/Net.jet:35,186`). This contradicts `#6701` c4's "met" evidence that no raw fd number reaches Core.
2. **The token generation can overflow (F7).** In `HostDescriptors.jet:88,94`, after 2^43 reuses of one slot a fresh token is non-positive or wrapped and `host_descriptor_find` refuses it. The descriptor then leaks, which safe Jet must never do (I1).
3. **Liveness has a time-of-check/time-of-use gap (F8).** Both lookup paths copy the descriptor number or mapping base out of the table, drop the mutex, and then make the syscall or copy (`HostDescriptors.jet:112-117,167-175,489-501`; `NetUnix.jet:271-282`). Safety rests entirely on Core's affine ownership of `Fd`/`SharedMemory`, and nothing machine-checks that assumption.
4. **The solver cannot prove a single leaf today (F3).** Leaf parameters are all `I64`, and the solver gives up with `machine_overflow` on any fixed-width arithmetic (`ProveObligations.jet:140-142`).
5. **Fault injection is answer-only and thread-local (F5).** It cannot choose an errno, and it cannot reach a spawned thread's entry, which is where the c10 failure most plausibly lives.
6. **The fuzzers are a second mechanism (F9).** The Wayland and XKB tests use a hand-rolled LCG and hand mutation instead of the `jet test` property engine, which violates I8. Neither has a per-input hang bound.

---

## 1. Grounded current state

### 1.1 Layers of the edge (top = trusted computing base)

|Layer|Where|Count (*counted*)|Contract today|
|---|---|---|---|
|`syscall` instruction sites (the real TCB)|`Compiler/JetBackend/Source/OS/Linux.jet`: `os_syscall_i64` (decl `:1407`, `syscall` `:1417`), `os_writev_stack_i64` `:3052/3073` (rax 20), `os_sigaction_stack_i64` `:3089/3116` (13), `os_sigprocmask_stack_i64` `:3135/3151` (14), `os_arch_prctl_stack_i64` `:3177/3194` (158), `os_signal_return` `:3222/3226` (15), `os_clone_i64` `:3367,:3376`|8 instructions in 7 asm functions. The only other `syscall` in the repo is the user test `Tests/Run/UnsafeAndRuntime/AsmSevenInputsPushToTheStack.jet`.|Prose `#[Unsafe("…"), FFI(asm)]` reasons plus a `; clobbers` comment|
|Typed fixed-number leaves|`os_<name>_i64` in `Linux.jet`|231 `os_*_i64` functions; 162 call `os_syscall_i64(I64{N}, …)` with a literal number|Prose `#Unsafe("…")` reasons, e.g. `os_read_i64` "writes at most `count` bytes into the caller's live buffer" (`:249-330`)|
|Dynamic-number leaves|`os_seccomp_reissue_i64` `Linux.jet:1256-1263` (caller `ComptimeServe.jet:358-371`); `os_syscall_forwarded_i64` `Linux.jet:1265-1270` (caller `Compiler/JetBackend/Source/Image/Loader.jet:2570`, the trace helper)|2|Prose|
|OS edge without a `syscall` instruction|The vDSO `__vdso_clock_gettime` lookup and call, `Compiler/JetRuntime/Source/Sync.jet:162-253` (used by `PerfSamples.jet:1116`)|1|Prose|
|Perf-counting wrappers|`host_sys_*` in `Compiler/JetRuntime/Source/HostSyscalls.jet` (1371 lines; header `:1-30` lists the categories that are not counted)|149|None. Each repeats its number in `host_sys_count(I64{N})`.|
|Direct leaf callers that bypass `host_sys_*`|`PerfSamples.jet` 185, `Alloc.jet` 26, `ObserveLive` 12, `Thread` 10, `Fault` 8, `CompilerMapped` 7, `StackSegment` 5, `Fiber` 4, `HostSpawn` 3, `Host` 3, `ProcessSignal` 2, and single sites in `Trap`, `Test`, `Sync`, `Secret`, `Scheduler`, `Observe`, `HostProcess`, `FFICallback`, `ComptimeServe`|≈274 call sites|n/a|
|Handle table (Core-facing)|`Compiler/JetRuntime/Source/HostDescriptors.jet`: token `(generation << 20) \| index` (`:20-22,94`); 32 B entry (fd, map addr, size, generation, `:28-30`); one mutex; `HOST_SHARED_MAX` 1 GiB, `HOST_READ_MAX` 16 MiB (`:24-26`)|`jet_sys_fd_*_raw` and `jet_sys_shared_*_raw` exports|Prose comments|
|Core surface|`Compiler/JetRuntime/Source/Public/Sys.jet` (`sys: module`, `#Import(c) priv …`); `Core/Sys/Sys.jet` `Fd` (`priv token`, `:1982`), `read_at` (`Int(0..9223372036854775807)`, `Int(1..16777216)`, `:2009`), `SharedMemory` (`:2159`), `write(offset: Int(0..1073741824))` (`:2192`)|n/a|Typed ranges at the Core boundary. These ranges are Jet's only machine-checked edge facts today.|

Runtime build: one pack, "linked once per toolchain" (`Compiler/JetBackend/Source/Image/RuntimePack.jet:1-3`). `Compiler/Toolchain/RuntimePack.jet` lowers `Compiler/JetRuntime/sources.list` (which includes `Compiler/JetBackend/Source/OS/Linux.jet`, `:4`) into one object plus a web partition. **Leaf machine code is therefore the same bytes at O0, O1, O2 and comptime.** The per-tier part of c2 reduces to three checks: every tier links the identical pack, the pack bytes are right, and no user code inlines a leaf.

### 1.2 Findings

**F1. Syscall numbers are written three times, with no gate.** They appear as `OS_SYS_*` constants (`Linux.jet:25-129`, partial), as literals in `os_*_i64`, and as literals in `host_sys_count(I64{N})`.

*Counted:*
- All 162 fixed-number wrappers match `linux-headers-7.1` `unistd_64.h`. 159 match by name and number. Three use Jet-only names with correct numbers: `map_untracked` → `mmap` 9, `unmap_untracked` → `munmap` 11, `remap_untracked` → `mremap` 25.
- All 147 joined `host_sys_*`/`os_*` pairs agree on the number.
- So today's numbers are correct. **No check keeps them correct**, and a name-based gate would already misfire on the three aliases. The table must map wrapper to kernel row explicitly.

**F2. Dynamic numbers escape any fixed table.**
- *Comptime reissue.* `os_seccomp_reissue_i64` reissues whatever call the comptime seccomp filter trapped. The handler reads rdi/rsi/rdx/r10/r8 from fixed `ucontext` offsets (+104/+112/+136/+56/+40, result at +144; `ComptimeServe.jet:350-365`) and passes the filter cookie as the sixth argument. **r9 is never forwarded**, so the reissue is correct only for file calls of arity ≤ 5. Nothing checks the filter's allow-list against arity.
- *Trace forwarder.* `os_syscall_forwarded_i64` sits in `Linux.jet` and is therefore *compiled into the runtime pack's source set*. Only the compiler's `Loader.jet` calls it. Whether pack liveness drops it is unverified.

**F3. Contracts are prose, and the solver cannot reach the leaves.**
- `#Pre`/`#Post` are ratified (`Compiler/Prelude/Markers.jet:117-133`).
- Sema already gives each clause a disposition. The IR emits nothing for a proven or stripped clause and an E3005 stop for a checked one (`Compiler/JetIR/Source/BuildContracts.jet:15-24`).
- `jet prove --lens solver` (`Compiler/JetCLI/Source/CLI/ProveSolver.jet`, 818 lines) reads *sema typed bodies*, not JetIR (`:1-9`). It certifies refutations with an independent checker.
- It returns `machine_overflow` for any arithmetic on a fixed-width name (`ProveObligations.jet:46-56,140-156`). Every leaf parameter is `I64`, so **no leaf obligation involving arithmetic is provable today.**
- c6 says "proves each leaf's JetIR". The solver has no JetIR front end. See ballot B1.

**F4. `host_sys_*` is not a choke point.** About 274 direct `os_*_i64` calls bypass it. A hook placed at `host_sys_*` would miss the allocator, fibers, threads, the fault path and perf sampling, which are exactly the code on the c10 path. The only complete choke points are `os_syscall_i64` plus the six other asm `syscall` functions.

**F5. The fault schedule cannot express c7.**
- `jet_rt_fault_check` (`FaultSchedule.jet:95-122`) answers *whether* to fail (0/1). It cannot say *which* errno.
- Its state is thread-local (`fault_allocation_state` TLS, `:41-47`), so a schedule armed on the test thread never reaches a spawned carrier's `jet_rt_thread_entry`.
- Arming allocates (`jet_rt_alloc`, `:43,60`), so consulting it from inside the allocator's own `mmap`, a clone child before TLS, or a signal handler would re-enter.
- The off path *is* right: `jet_fault_should_fail` is one load of `fault_check_code` (`:86-90`). That is the template to reuse.

**F6. Raw fd numbers reach Core in safe code (I1, contradicts `#6701` c4).**
- `sys_rt.close_fd(fd: Int)` is an ordinary import (`Public/Sys.jet:51`) that closes any number (`HostProcess.jet:52-58`).
- `Core/Sys/Sys.jet` wraps it in `#Unsafe` (`:1972`). But `Core/Net/Net.jet:2107-2111` `priv close_inherited_range` calls the import directly from safe code.
- `inherited_listeners` (`:2137-2194`) accepts `LISTEN_FDS` up to 1,048,576 (`:2150`). On the first fd that is not a listener it closes `3 .. 3+count-1` (`:2171,2179`).
- `LISTEN_PID` is checked against `sys.pid()` (`:2140`), but `exec env LISTEN_PID=$$ LISTEN_FDS=… prog` keeps the pid, so whoever controls the environment controls the range.
- By inspection, that range can include descriptors the runtime owns (token-table entries, perf and observe fds, the comptime channel). A later token close then closes a *reused* number.
- `unix_listener_adopt(fd: Int)` / `tcp_listener_adopt(fd: Int)` (`Public/Net.jet:35,186`) also adopt a raw number that may already be token-owned, which gives two owners and a double close.

**F7. Generation overflow leaks descriptors.**
- `host_descriptor_insert` bumps `generation` with no bound (`:88`) and returns `(generation << 20) | index` (`:94`).
- From generation 2^43 onward the token is ≤ 0 or wrapped. `host_descriptor_find` rejects `token <= 0` and any generation mismatch (`:49,54`), so the new `Fd` can never be closed and its slot is occupied forever.
- 2^43 reuses of one slot is about 101 days at 10^6 opens per second. A long-lived server reaches that.
- This is exactly c1's "no overflow" obligation, and it is a real bug.

**F8. Lookup is not use.**
- `host_descriptor_number`/`host_descriptor_read`/`host_shared_span` copy the fd or mapping base under the mutex and release it *before* the syscall or byte copy (`HostDescriptors.jet:99-117,489-501`). The same holds in `net_unix_send_fds_once` (`NetUnix.jet:270-282`).
- A concurrent `host_descriptor_release` (`:120-142`) unmaps and closes inside that window.
- Only Core's affine ownership prevents this today. The comment at `:173-174` ("the caller's Fd keeps the descriptor open") states the assumption in prose only.
- `#6701` c5 (`fd_use_after_close`) is the open criterion that owns this.
- Minor: every lookup heap-allocates 24 bytes (`:113,490`). A forced allocation failure inside a lookup aborts rather than returning an error.

**F9. The fuzzers duplicate the property engine (I8), and nothing bounds a hang.**
- Wayland: `Core/UI/Wayland.jet:3378-3528` hand-rolls `WireDraws` (a 31-bit LCG) with `WIRE_FUZZ_SEED: 6703` (a card number used as a seed constant) and `WIRE_FUZZ_ROUNDS: 20000`.
- XKB: `Core/UI/Xkb.jet:2244-2269` runs deterministic truncation every 3rd byte and single-byte swaps every 11th.
- The canonical engine already exists: parameterized `#Test fn` with choice sequences, shrinking, `JET_PROP_SEED`, `--iterations`, a corpus and guided generation (`Compiler/JetRuntime/Source/TestProperty.jet:1-33`; `Compiler/JetCLI/Source/CLI/TestFuzzCorpus.jet`).
- Neither test bounds a single input's run time. A hang is reported only by the outer harness timeout, with no reproducer.

**F10. The c10 flake is inside the scope of every fix above.**
- The fixture `Tests/Cases/FiberLiveness/Fixtures/RefusedCarriers/main.jet` caps `RLIMIT_AS` at VmSize + 8 MiB, then spawns 64 tasks with `JET_SCHEDULER_THREADS=32`, at O0 and `--release`.
- Spawn path: `Scheduler.jet:1555-1601` `scheduler_start_worker_try` → `Thread.jet:701-749` `thread_spawn`.
- `thread_room` (`Thread.jet:648-656`) probes with a `PROT_NONE` map and unmaps immediately. That is a check-then-act against concurrent heap growth on other carriers.
- The child entry `jet_rt_thread_entry` (`Thread.jet:477-514`) runs `fault_stack_start` (`Fault.jet:112-125`, a 256 KiB `alloc_map_try`; **on failure it silently runs with no alternate signal stack**), then `perf_samples_thread_start`, then `stack_arm`.
- `Thread.jet:658-665` notes that allocations made after the stack "would abort the process" under a capped address space.
- There is no `Tests/known-failing.tsv` row for this case.

**F11. Existing gates to reuse rather than duplicate.**
- `Tools/Agent/UnsafeRatchet.jet` keeps its baseline in `Docs/Spec/safety.md` (`<!-- memory-kernel:outside 0 -->` at line 242). It has 1816 regions: Compiler 847, Core 201, Docs 7, Examples 51, Jetpack 4, Tests 678, Tools 28. `REGION_CLASSES` includes "syscall".
- `Tests/Guards/unsafe_regions_reviewed.jet`, `Tests/Guards/memory_kernel_single_home.jet`, `Tests/Guards/runtime_leaf_exports.jet`.
- The checked heap's code-word install: `alloc_check_take_code` / `jet_rt_alloc_check_init`, `Alloc.jet:104-119,768-788`.
- The mapping sentry `core_mem.mapped` in `os_map_with` (`Linux.jet:198-203`).
- `jet audit foreign` (`Compiler/JetCLI/Source/CLI/AuditForeign.jet`) audits *one executable entry*. c5 does not name which entries.
- A Jet x86-64 decoder exists: `Compiler/JetBackend/Source/X64/Decoder.jet`, tested by `Compiler/JetBackend/Tests/X64Decode.jet`.

**F12. The web tier has no syscall leaves.** The web partition reaches the host through imports. I did not verify whether every Core API that reaches a leaf (`Fd`, `SharedMemory`, unix sockets) is refused by sema or served by the host on web. I9 requires one or the other, so this is an open sweep (R5).

---

## 2. Strongest existing solutions

|Peer|Source|Mechanism|Take|Refuse|
|---|---|---|---|---|
|**rustix + linux-raw-sys**|github.com/bytecodealliance/rustix; github.com/sunfishcode/linux-raw-sys|Safe typed wrappers over raw inline-asm syscalls. Numbers and structs come from `bindgen` over kernel headers per architecture.|The closest peer to Jet's design: one asm door and typed wrappers, with numbers checked against the kernel's own table.|Committed generated output (D-ONCE-LAW1: one hand-written home with a guard), and trusting any table without checking the *emitted* code.|
|**Rust I/O safety (RFC 3128)**|rust-lang.github.io/rfcs/3128-io-safety.html|`OwnedFd`/`BorrowedFd`/`AsFd`; forging from a raw number (`FromRawFd`) is `unsafe`.|A raw-fd import must carry the unsafe fact (D-MEMRAW-EFFECT1). Safe Core must never pass a number it did not receive from a token.|Leaving the raw escape hatch on a safe path, as `close_inherited_range` does.|
|**Rust std verification + Kani contracts**|github.com/model-checking/verify-rust-std; model-checking.github.io/kani|`#[requires]/#[ensures]` on `unsafe` std functions, `#[kani::proof_for_contract]` harnesses, CI-tracked proof status.|One contract per unsafe function, a proof-record per contract, CI failing on missing or stale records.|An external SAT/CBMC solver; c6 forbids it.|
|**Go syscall tables + `internal/poll.FD`**|go.dev/src/syscall/zsysnum_linux_amd64.go (`mksysnum`); go.dev/src/internal/poll/fd_mutex.go|Generated number table. Each fd carries a reference-counted mutex, so `Close` waits for in-flight users and no number is reused mid-call.|Use-counted descriptor entries that close the F8 window inside the runtime instead of relying on caller discipline.|The generated table (the one table here is hand-written and guard-checked, §3.1); Go's runtime-wide netpoller coupling.|
|**Zig `std.os.linux`**|ziglang/zig `lib/std/os/linux/syscalls.zig`, generated by `tools/generate_linux_syscalls.zig`|The `SYS` enum is generated from `syscall_64.tbl` by a committed tool.|`syscall_64.tbl` as the reference the table's numbers are checked against.|A committed generator plus a committed output (D-ONCE-LAW1 prefers one home with a guard); untyped `usize` for every argument at the wrapper boundary.|
|**seL4**|sel4.systems/Info/FAQ/proof.html; Sewell, Myreen, Klein, "Translation Validation for a Verified OS Kernel", PLDI 2013|Isabelle refinement proofs of C. Binary translation validation removes the compiler from the TCB.|Prove at source, translation-validate to the binary, and *state the TCB honestly* (asm, kernel ABI, hardware).|Isabelle-scale proof effort. Jet's leaves need linear facts plus a frame.|
|**CompCert / Alive2**|compcert.org; github.com/AliveToolkit/alive2|Validate each compilation rather than verify the compiler.|c2 as translation validation: decode the pack and check every `syscall` site against the table.|Treating a passing source proof as a proof of the machine code.|
|**SibylFS**|Ridge et al., SOSP 2015; sibylfs.github.io|An executable POSIX file-system model used as a test oracle against real kernels, with explicit looseness where POSIX allows a choice.|c3 as a *loose* executable model. Fd numbers follow lowest-free, but mapping addresses are a kernel choice, so the model checks properties of an address, not the address itself.|Pretending the model predicts ASLR or kernel-internal choices.|
|**Android fdsan**|android.googlesource.com/platform/bionic/+/master/docs/fdsan.md|An owner tag per fd; closing with the wrong tag aborts.|The c4 ledger: each entry carries an owner (token generation, or "inherited", "runtime"). A raw close of an owned fd is a checked-mode stop.|Making it always-on in release; the perf gate forbids that.|
|**Valgrind `--track-fds`**|valgrind.org/docs/manual/manual-core.html|A shadow fd ledger reported at exit.|A leak report at exit in checked mode (D-LEAK-GATE1 already gates heap leaks).|A dynamic binary translator.|
|**SQLite anomaly testing**|sqlite.org/testing.html|Fail the Nth allocation or I/O call, increment N until the run completes, and assert recovery each time.|The fail-each-site loop that D-TESTFAULT1 already adopted, extended to leaves with an errno choice.|Exercising only the allocation channel.|
|**strace `--inject`**|man7.org/linux/man-pages/man1/strace.1.html|`-e inject=read:error=EINTR:when=3` by syscall and occurrence.|Selector = syscall name, plus errno, plus Nth occurrence, *including other threads*.|ptrace from outside: it breaks I9 (not in-tier) and perturbs timing.|
|**FoundationDB simulation**|apple.github.io/foundationdb/testing.html|Deterministic seeded simulation, with BUGGIFY fault points.|Every injected failure is reproducible from (seed, selector, n).|A simulated OS replacing the real kernel (c3 requires the real kernel).|
|**Koka / OCaml 5 effects, Roc platforms**|koka-lang.github.io; ocaml.org/manual/effects.html; roc-lang.org/platforms|The host boundary as a handler/platform, so injection is a handler.|The edge is one capability boundary with one door.|Dynamic handler dispatch on the compiled hot path. Jet's door is a code word, not a handler stack.|
|**Fuchsia Zircon handles**|fuchsia.dev/fuchsia-src/concepts/kernel/handles|Handle values are not raw kernel indices, and reuse is made unlikely by construction.|Generation-tagged tokens, as `HostDescriptors` has, with *bounded* generations (F7).|Unbounded counters packed into a fixed word.|
|**libxkbcommon fuzz / Go native fuzzing**|github.com/xkbcommon/libxkbcommon/tree/master/fuzz; go.dev/doc/security/fuzz|Seed corpus, per-input timeout, minimized crashers committed.|A per-case time/step bound that turns a hang into a failing, replayable choice sequence.|A second fuzz engine.|
|**Swift System `FileDescriptor`**|github.com/apple/swift-system; SE-0390 (`~Copyable`)|A raw `Int32` wrapper with no ownership until non-copyable types arrived.|Negative example: without affine ownership "not after close" is unprovable. Jet's `Fd` already has affine ownership, so build on it.|Copyable descriptor values.|

---

## 3. Unified single-mechanism architecture

### 3.1 One source of truth: the leaf table

There is **one** syscall table, and each number appears in it exactly once. This review does not add a second one. The table is `Compiler/JetBackend/Source/OS/LinuxSyscalls.jet`, designed in the shrink-unsafe review of `#6976` (`2026-12-14-shrink-unsafe-review.md` §3.2, criterion N2 there), which owns the file, its row shape and its policy:

- It is **hand-written and guard-checked, never generated or committed as generated output**. The tie-break is D-ONCE-LAW1 ("say it once, with a guard"): one home per truth, with a guard that proves every consumer derives from it. A second, generated table in `Compiler/JetBackend/Source/OS/` with its own generator would be a second truth for the same meaning (I8), so this review proposes none.
- It replaces the hand block `Linux.jet:25-129` and the 162 literal numbers (the `#6976` Slice A cutover).
- The kernel numbers are checked once against `syscall_64.tbl` / `unistd_64.h` when a row is added or changed, and the kernel tag used is stated in that commit body. x86-64 syscall numbers are ABI-stable, so no committed generator is needed to keep them true.

What this card adds is **contract columns on the same rows**, not a new table. `#6976` already gives each row a number, a name, argument kinds (`SysArg`), a `use` class, a `comptime` flag and a web class. This card extends the row type, in the same file, with:

- arity;
- a **role per argument** that refines the argument kind and *is* the frame: `In(len_arg)`, `Out(len_arg)`, `FdUse`, `FdNew`, `FdClose`, `MapNew(len_arg)`, `MapEnd(len_arg)`, `Value(lo..hi)`, `Flags(mask)`. The roles bind a buffer to its length argument, which `SysArg`'s `InBytes`/`OutBytes`/`Length` do not;
- the documented errno set;
- the injection class: `Pre` (the kernel fails with no side effect) or `Shape` (the kernel succeeds and the hook shrinks an input so the *kernel itself* produces the short or truncated result);
- tier notes: `comptime-reissue-allowed` (refining `#6976`'s `comptime` flag for the reissue path, arity ≤ 5) and `pack-absent` (for `os_syscall_forwarded_i64`).

The non-number leaves (the 7 asm functions with their own `syscall`, the vDSO call and libc `pthread_create` on C-linking programs) get rows in the same file, keyed by wrapper symbol. The three F1 aliases resolve explicitly through the row names. The exact column names and the row shape for non-number leaves are settled with `#6976`'s owner in one schema (§5.6 R12), so the two cards never ship two row types.

The table file joins `Compiler/JetRuntime/sources.list`, because the checked-mode ledger reads the roles at run time. These are runtime-internal types, not user-facing surface, so I7 is not engaged.

Consumers:

|Consumer|Reads|Proves|
|---|---|---|
|`Tests/Guards/runtime_leaf_contracts_complete.jet`|`LinuxSyscalls.jet` + `Linux.jet` + `HostSyscalls.jet` + pack symbol list|every `syscall`-reaching function has exactly one row and vice versa; every row has its contract columns; comptime reissue allows only arity ≤ 5 (F2); vDSO and libc-spawn edges have rows (c1, c5). The "every literal is a table constant" and "`host_sys_count` uses the same constant" checks belong to `#6976`'s `Tests/Guards/syscall_table.jet` and are not duplicated here.|
|`syscall_table_matches` (`Compiler/JetRuntime/Tests/SyscallTableMatches.jet`)|pack bytes via `X64/Decoder.jet`|every `0F 05` lies in one of the 7 asm leaves; the fixed-rax leaves load the table number; `os_syscall_i64` maps args to rax/rdi/rsi/rdx/**r10**/r8/r9 (the classic rcx-vs-r10 bug); each tier's image embeds the identical pack hash; `os_syscall_forwarded_i64` is absent from the pack (c2)|
|Hook (§3.2)|roles + errnos|ledger checks (c4) and injection domain (c7)|
|Model (§3.3)|roles|the c3 operation alphabet|

### 3.2 One door, one hook, zero cost when off

The asm generic leaf is renamed `os_syscall_raw_i64`. `os_syscall_i64` becomes the Jet-level door that all 162 fixed-number wrappers and both dynamic leaves already call, so the ≈274 bypassing call sites (F4) are covered with no caller edits.

The door **keeps its caller duty**. Today the asm leaf is `#[Unsafe(…), FFI(asm)]` (`Linux.jet:1406`): every caller owes the "valid machine-word arguments" contract. A Jet door with a safe signature and an inner `#Unsafe` block would *scrub* that duty (D-UNSAFE-SCOPE1=A: a block only scrubs), turning today's raw door into a safe universal syscall that any code able to reach the OS module could call. That is an I1 hole, and it contradicts `#6976`'s rule that dynamic-number wrappers stay Raw (its §3.3). So the door is a function-level `#Unsafe("…")` function, like `os_syscall_forwarded_i64` at `Linux.jet:1266-1270`, and the hook runs *inside* that duty. After the D-UNSAFE-SCOPE1 rename lands, the same door carries a written `-[Raw]>` row instead of the function-level marker; in both spellings the ≈274 callers keep their obligation.

Sketch (illustrative, in today's spelling; the leaf names are runtime-internal):

```jet
// Installed only by an armed fault schedule or a checked build; 0 otherwise,
// so every leaf pays one load and one predictable branch.
^os_leaf_code: I64{0}

#Unsafe("a raw Linux x86-64 syscall; the caller supplies the syscall's valid machine-word arguments")
os_syscall_i64: fn(number: I64, a1: I64, a2: I64, a3: I64, a4: I64, a5: I64, a6: I64) -> I64 {
    if os_leaf_code == I64{0} {
        return os_syscall_raw_i64(number, a1, a2, a3, a4, a5, a6)
    }
    os_leaf_checked(number, a1, a2, a3, a4, a5, a6)
}
```

`os_syscall_raw_i64` keeps the asm leaf's `#[Unsafe(…), FFI(asm)]` marking, and `os_leaf_checked` is itself a function-level `#Unsafe` function with the same duty, so no step on either path scrubs the caller's contract.

- The six other asm functions with their own `syscall` get the same two-line guard in their single Jet caller each.
- `os_leaf_checked` (`Compiler/JetRuntime/Source/LeafCheck.jet`) runs four steps in order:
  1. consult the fault schedule;
  2. ledger pre-check;
  3. the raw call, shaped if needed;
  4. ledger post-update.
- One hook serves both c4 and c7. This is I8 applied: two needs, one interposition point.
- **Hard constraints on the hook** (each has a row in §4):
  - it never allocates through `jet_rt_alloc`; ledger and schedule rows live in one untracked mapping made at install time through the raw leaf;
  - it is a no-op pass-through when the TCB marks signal-handler context or a pre-TLS clone child, and it counts those passes;
  - the clone child's TCB-less window is bounded by `os_clone_i64` itself.

`host_sys_*` counting can then fold into the hook (count by number when the perf code word is installed). That deletes the third copy of every number. It is in scope, but it lands only with the perf proof in R11.

### 3.3 One model: the ledger is the oracle

`Compiler/JetRuntime/Source/LeafLedger.jet` is a **pure** transition function over plain data. It takes the state, the leaf row, the arguments and the result, and returns the next state and a verdict.

- **Fd state:** a table of open numbers, each with an owner tag (`Token(gen)`, `Runtime`, `Inherited`, `Raw`) and `CLOEXEC`. Allocation is lowest-free, and `F_DUPFD` is lowest-free ≥ arg.
- **Mapping state:** an interval set with protection, plus the existing `core_mem.mapped` sentry account.

The same function serves two uses:

- **c4:** the checked-mode hook calls it on the live process and stops on these violations. Each violation class gets its **own new registered diagnostic code** in `Compiler/Prelude/Diagnostics.jet`, with what/why/fix text and a UI snapshot (I4). E3005 is **not** reused: it is the contract stop (`BuildContracts.jet:15-24`, consumed as a contract failure by `ProveReport.jet:1198`), and reusing it for ledger violations would give one code two meanings. The codes are taken from the next free numbers at build time and listed in §5.3:
  - use of a closed or unowned fd;
  - a raw close of a token-owned fd (fdsan);
  - an `In`/`Out` range outside a live mapping, the checked heap, or the current stack;
  - unmapping part of a foreign mapping;
  - a generation change across a call (the F8 window detected after the fact).

  Leaks are reported at exit under D-LEAK-GATE1.
- **c3:** `fd_model_differential` generates random operation sequences from the role alphabet, runs each against the real kernel in a quiescent child process (runtime background fds pinned below a floor), and compares every result and errno with the model. Comparison is loose where POSIX leaves a choice: mapping addresses are checked for page alignment and non-overlap, not equality.

So c3 *validates the very code* c4 trusts. Without this, the ledger would be a second, unvalidated model of the kernel.

### 3.4 Contracts and proofs: split by what each tool can decide

- **Arithmetic and range half.** `#Pre`/`#Post` go on the typed wrappers and on `HostDescriptors` helpers. Examples: `count >= 0`, `count <= HOST_READ_MAX`, `offset <= size`, generation `< 2^43`, and `result >= -4095` with `result < 0` implying `-result` is in the row's errno set.
  - The solver gains **fixed-width side obligations**: it replaces the `machine_overflow` give-up with `lo ≤ e ≤ hi` obligations; `wrapping(…)` stays opaque unless proved in range.
  - It stays Presburger with certificates, so this is the same solver and no second engine (D-PROVE-SOLVER1).
- **Liveness and frame half.** "`buffer` is live for `count` bytes" and "`token` stays open for the call" are *not* Presburger facts.
  - Statically, they are recorded in each proof record as **named assumptions** derived from the row's roles.
  - Dynamically, the c4 ledger checks them.
  - The c9 post-build review must attack exactly this assumption list.
- **Proof records.** `Compiler/JetRuntime/Assets/LeafProofs.tsv` holds, per row: the leaf, a body hash, the obligation count, a certificate digest and the assumptions.
  - A guard (`leaf_contract_proofs`) re-runs the solver and checks every certificate.
  - The toolchain's runtime-pack build compares only hashes and refuses a stale or missing record. That costs no solver time on the build path, which protects the compile-speed target and D-WD12's opt-in lens (ballot B2).

### 3.5 Fault injection

- The schedule is extended, not replaced (D-TESTFAULT1).
- Leaf selectors are `sys.<kernel name>` with an errno payload from the row's documented set; arming anything else is a refusal.
- Leaf rows are **process-wide**: atomic counters in the hook's mapping, so the Nth `mmap` in a *spawned carrier* is selectable (F5, c10).
- `Pre`-class errors return `-errno` without calling the kernel. That is sound only where the kernel documents no side effect: EINTR before any transfer, EAGAIN, ENOMEM on `mmap`, EMSGSIZE.
- `Shape`-class errors shrink an input so the kernel produces the result itself. A short `count` gives a short read. A smaller `msg_controllen` gives `MSG_CTRUNC`, and the kernel itself closes the excess received fds, so injection cannot fake an fd leak or hide one.
- "Every error path runs" is proven with JetRuntime `Coverage.jet` branch arms in the test image. Each errno-handling arm reached by its injection is listed in the test's expected output.

### 3.6 Fuzzing

- Both parsers move to parameterized `#Test fn` properties over `[U8]` built from the existing grammar-aware draws (interface names, hostile lengths). The seed and iteration budget come from `JET_PROP_SEED` and `--iterations` as set by the `wayland_xkb_fuzz` test.
- `WireDraws`, `WIRE_FUZZ_*` and the XKB hand-mutation loop are deleted.
- A per-case bound comes from a harness watchdog inside `TestProperty.jet` (an internal constant, no new user surface). It turns a hang into a failing case whose choice sequence is written to the corpus.

### 3.7 Tier map (I9)

|Tier|Leaves|Hook / ledger / injection|
|---|---|---|
|O0 (`jet run`, `jet dev`), O1, O2|Same pack bytes (checked by `syscall_table_matches`)|Same code word; identical meaning|
|comptime|Same pack under the seccomp filter; refused calls are a defect exit, and reissue is allowed only for table rows marked `comptime-reissue-allowed` with arity ≤ 5|Same hook. Injection is not armed at comptime (only test images arm).|
|web|No syscall leaves|Every Core API reaching a leaf has a sema refusal or a host-import meaning (sweep R5). The ledger and injection are not applicable, and the guard states that per row.|

---

## 4. Adversarial attack matrix

|#|Claim attacked|Attack|Disposition|
|---|---|---|---|
|A1|"Every leaf has a contract" (c1)|The leaf set is not just `os_*_i64`. It also includes 7 asm functions, 2 dynamic-number leaves, the vDSO call, and libc `pthread_create` on C-linking programs.|**Mitigate.** The guard enumerates by *reachability to a `syscall` instruction or vDSO/libc call in the pack*, not by name prefix.|
|A2|"A leaf-body proof proves safety" (c6)|Leaf bodies only forward to `os_syscall_i64`, so a body proof is near-vacuous. The load-bearing facts are caller-side liveness and range.|**Reject as stated; mitigate.** Proofs cover caller-side `#Pre` discharge plus the arithmetic in `HostDescriptors`/`NetUnix`. Liveness is a named assumption checked by c4. The record lists assumptions so nothing is hidden.|
|A3|"Presburger can prove the frame"|"`buffer` owns `count` live bytes" needs a heap/region model.|**Reject.** Split the obligation (§3.4). Claiming a static frame proof would be false.|
|A4|"The solver works on leaves"|`machine_overflow` on all `I64` arithmetic (F3).|**Mitigate.** Fixed-width side obligations, with a solver test that a known-overflowing expression yields a counterexample.|
|A5|"Proof over JetIR"|The solver reads typed bodies, and IR optimization could reorder arguments.|**Ballot B1.** Either (a) add a JetIR front end for leaf bodies, or (b) prove on typed bodies and let `syscall_table_matches` translation-validate the emitted code. I recommend (b) + (a) for leaves only if the owner keeps the wording.|
|A6|"Fails the build" (c6)|Running a solver on every toolchain build hurts the 30M LOC/s target and contradicts D-WD12's opt-in lenses.|**Ballot B2.** I recommend a hash-freshness check in the build plus a solver re-run in the guard.|
|A7|"The table derived from syscall_64.tbl is the truth"|Kernel numbers are stable, but *availability* is not: landlock (446) returns ENOSYS on older kernels, and the minimum supported kernel is undeclared.|**Ballot B3** (minimum kernel). Rows newer than it must list ENOSYS, and injection must exercise it.|
|A8|"Per-tier emission matches" (c2)|The pack is built once, so a per-tier diff is trivial. The real risks are a different pack in some tier, user asm, or inlining.|**Mitigate.** Pack hash per tier image, a decoder sweep of every `0F 05`, and user `FFI(asm)` syscalls reported by `jet audit foreign` (not runtime leaves).|
|A9|"Reissue is generic"|r9 is dropped and the cookie occupies a6 (F2).|**Mitigate.** A table arity column plus a guard that every row with `comptime-reissue-allowed` has arity ≤ 5. A filter allowing a 6-arg call fails the build.|
|A10|"Fault hook is free"|It adds a load and branch to every syscall.|**Mitigate.** R11: two syscall-heavy perf cells (file I/O and socket service) measured with the hook off. Must be under the noise band and below peers (strict gate). The hook must not inline its slow path.|
|A11|"Injection is faithful"|A fake EINTR after a partial transfer, or a fake CTRUNC, can invent states the kernel never produces.|**Mitigate.** The `Pre`/`Shape` classes: pre-call errors only where documented side-effect-free; truncation produced by the kernel itself.|
|A12|"Thread-local schedule reaches c10"|It doesn't (F5).|**Mitigate.** Process-wide leaf rows with atomic counters in a pre-made mapping.|
|A13|"The hook is re-entrancy safe"|An `mmap` inside the allocator, a clone child before TLS, signal handlers (`os_signal_return`, the crash-path `write`).|**Mitigate.** No `jet_rt_alloc` in the hook. TCB context flags give a counted pass-through. Cases inject inside allocator growth and inside a signal handler.|
|A14|"Ledger proves not-after-close"|The F8 window is real, and the ledger only sees it afterwards.|**Mitigate at the root (R3).** A use count per entry (Go `fdMutex`): release waits for zero users; lookup returns a pinned entry. The ledger's generation recheck then becomes a regression detector, not the defense.|
|A15|"The model predicts the kernel"|ASLR addresses, runtime background fds (perf sampler, scheduler), `/proc` races.|**Mitigate.** Loose comparison (SibylFS). The differential runs in a quiescent child with background fds below a floor. A divergence goes to triage, never an auto-edit of the model.|
|A16|"1M sequences is strong"|Sequential sequences say nothing about cross-thread races.|**Accept the limit explicitly.** c3 is sequential conformance. Concurrency is covered by R3 plus `#6701` c5. The receipt must say so.|
|A17|"20 passes in a row proves c10"|At a 5% flake rate, P(20 passes, unfixed) = 0.95^20 ≈ 0.36.|**Mitigate (R4).** A deterministic reproducer via leaf injection (ENOMEM at the child's Nth map) that fails before the fix and passes after, *plus* the card's 20-run. Name the race only after `jet debug` captures siginfo (signal, `si_code`, `si_addr`, thread).|
|A18|"Root cause of c10 is known"|It is not.|**Hypotheses only:** H1, an alt-stack map fails silently in the child, then a fault is delivered with no alt stack; H2, the `thread_room` probe passes but a concurrent heap growth takes the room; H3, an aborting (non-try) allocation on the child path (`Thread.jet:658-665`) raises a signal under the cap. Each has an injection that discriminates it.|
|A19|"No raw fd reaches Core" (`#6701` c4)|F6: `close_inherited_range`, `*_listener_adopt(fd: Int)`.|**Defect (R1).** A runtime-side inherited-fd snapshot taken at start before the runtime opens any fd. Adoption and close only from that snapshot, by index. The raw `close_fd` import carries the unsafe fact. `close_inherited_range` is deleted. A case sets a lying `LISTEN_FDS` and expects no runtime fd closed.|
|A20|"Tokens never overflow"|F7.|**Defect (R2).** Retire a slot when its generation reaches 2^43−1 (never reuse it). `#Post` on insert: token > 0. A case drives the generation to the bound through a test hook.|
|A21|"Ratchet only falls" (c5)|`UnsafeRatchet` compares against a baseline in the tree that the same commit can raise.|**Mitigate.** `unsafe_site_ratchet` compares against the merge-base's baseline. The Raw rename (D-UNSAFE-SCOPE1) must land first, or the ratchet is migrated twice.|
|A22|"`jet audit foreign` exits 0" (c5)|It audits one entry, and c5 does not say which.|**Gap (R9).** Name the set: every `Examples/` executable entry plus the runtime test images, with `--keep-going`.|
|A23|"Fuzzed on a fixed seed budget" (c8)|A second engine (I8), no hang bound, and a card number used as a seed constant.|**Mitigate (R8).** Property engine, watchdog, corpus. Delete the LCG.|
|A24|"Checked mode is just a flag"|The ledger and hook must not change program meaning (I9) and must be off in release.|**Mitigate.** The code word is installed only by `jet_rt_alloc_check_init`'s sibling under `--checked-alloc` (D-CHECKED-BUILD1). cases/goldens pass identically in both modes, recorded in the c4 receipt.|
|A25|"Seccomp default allowlist is part of this"|Scope creep into an owner question.|**Reject.** It stays a separate owner ballot per the card body. The table's roles are the natural input to it later.|
|A26|"Proven against the kernel"|Kernel bugs, hardware, the asm encoder and the decoder are all in the TCB.|**Accept and state it.** The claim is "conforms to documented kernel behavior on the tested kernels". The TCB is listed in `Docs/Spec/safety.md`.|

---

## 5. Verdict and binding cutover

### 5.1 Verdict

**CONDITIONAL PASS.** Build the single table / single door / single model mechanism of §3 in the stages below. Do not build c1–c8 as separate mechanisms. Do not let any doc, release note or card closure say "proven" until c9's post-build review lands.

### 5.2 Bootstrap staging (one heavy job at a time, each stage separately landable)

|Stage|Content|Proof of no behavior change / of gain|
|---|---|---|
|S0|The D-UNSAFE-SCOPE1 `#Raw` rename and its exemption deletion land. No Tower card has a criterion that builds them yet (§5.6 R13), so this stage has no owner until the orchestrator files one; this card waits for it.|n/a|
|S1|`#6976` Slice A lands `LinuxSyscalls.jet` and its `syscall_table` guard (owned there). This card adds the contract columns and non-number leaf rows to that file, plus the `runtime_leaf_contracts_complete` guard; no codegen change.|The guard passes on the current tree (the F1 numbers already agree).|
|S2|`#6976` Slice A cuts all 162 literals, the `OS_SYS_*` hand block and the `host_sys_count` literals over to the table constants (owned there; this card does not re-do it).|**The runtime-pack bytes are identical** before and after (hash), on `jet build --profile dev Compiler -- --rebuild-core`.|
|S3|`syscall_table_matches` (decoder sweep, pack hash per tier).|It passes on the S2 pack, and a deliberately swapped r10/rcx scratch build fails it.|
|S4|Door rename (`os_syscall_raw_i64`), `os_leaf_code`, `LeafCheck.jet` pass-through.|R11 perf proof on two cells, plus `jet test Tests/Guards`.|
|S5|`LeafLedger.jet` + checked-mode install + `fd_ledger_` cases; R1, R2, R3 fixes.|Each F6–F8 case fails on S4 and passes on S5.|
|S6|`fd_model_differential` (1M sequences; timed heavy job) + receipt.|Receipt.|
|S7|Fault schedule errno/process-wide extension + `leaf_fault_injection_*` + coverage arms; the c10 reproducer, then the c10 fix.|The reproducer fails before and passes after, plus 20 consecutive passes under load at O0 and `--release`.|
|S8|Solver fixed-width obligations, proof records, the pack-build freshness check (after B1/B2).|`leaf_contract_proofs`, plus a solver unit test with a counterexample.|
|S9|Fuzz migration (`wayland_xkb_fuzz`).|Fixed seed and budget, no hang or panic, minimized corpus committed.|
|S10|`unsafe_site_ratchet`, the `jet audit foreign` sweep, the safety.md TCB section; then the c9 post-build review.|The close gate: `jet check --keep-going`, `jet test Tests/Guards`.|

### 5.3 Files

|Action|Path|What|
|---|---|---|
|Modify|`Compiler/JetBackend/Source/OS/LinuxSyscalls.jet` (added by `#6976` Slice A)|Contract columns: arity, roles, errnos, injection class, tier notes; rows for the 7 asm leaves, the vDSO call and libc spawn|
|Add|`Compiler/JetRuntime/Source/LeafCheck.jet`|Hook: schedule → ledger → raw/shaped call → ledger; function-level `#Unsafe` (later `-[Raw]>`), never a scrub|
|Add|`Compiler/JetRuntime/Source/LeafLedger.jet`|Pure fd/mapping model (ledger + oracle)|
|Add|`Compiler/JetRuntime/Assets/LeafProofs.tsv`|Proof records (hash, obligations, certificate digest, assumptions)|
|Add|`Tests/Guards/runtime_leaf_contracts_complete.jet`|Leaf ↔ row bijection and contract-column completeness (§3.1)|
|Modify|`Compiler/Prelude/Diagnostics.jet`|New registered codes, one per §3.3 ledger violation class, each with what/why/fix text; E3005 unchanged|
|Add|`Tests/UI/CheckedAlloc/fd_ledger_*.{jet,stderr}`|One UI snapshot per new ledger code|
|Modify|`Compiler/JetRuntime/sources.list`|Add the two runtime files (the table file is added by `#6976`)|
|Modify|`Compiler/JetBackend/Source/OS/Linux.jet`|`os_syscall_i64` → function-level `#Unsafe` Jet door over `os_syscall_raw_i64` (the asm leaf, renamed, keeps `#[Unsafe(…), FFI(asm)]`); guards on the 6 other asm callers; `#Pre`/`#Post` on wrappers with arithmetic. The hand constants and literals are cut over by `#6976`.|
|Modify|`Compiler/JetRuntime/Source/HostSyscalls.jet`|`host_sys_count` folds into the hook (R11); the constant cutover itself is `#6976`'s|
|Modify|`Compiler/JetRuntime/Source/HostDescriptors.jet`|Bounded generation and slot retirement (R2); pinned lookup with a use count (R3); inherited-fd snapshot API (R1); no heap allocation per lookup|
|Modify|`Compiler/JetRuntime/Source/NetUnix.jet`|`net_unix_send_fds_once` uses pinned lookups (R3)|
|Modify|`Compiler/JetRuntime/Source/Public/Sys.jet`, `Public/Net.jet`; `Compiler/JetFoundation/Source/Registry/RuntimeInterface.jet:415`|Raw `close_fd` import carries the unsafe fact; `*_listener_adopt` takes an inherited-snapshot index, not `fd: Int`|
|Modify|`Core/Net/Net.jet`|`inherited_listeners` over the runtime snapshot; delete `close_inherited_range`|
|Modify|`Compiler/JetRuntime/Source/FaultSchedule.jet`, `FaultAllocation.jet`|Errno payload, `sys.*` selectors, process-wide leaf rows, no allocation on the check path|
|Modify|`Compiler/JetRuntime/Source/ComptimeServe.jet`|Reissue refuses rows without `comptime-reissue-allowed`/arity ≤ 5|
|Modify|`Compiler/JetRuntime/Source/Thread.jet`, `Fault.jet`, `Scheduler.jet`|The c10 fix, once named (never silently running without an alt stack)|
|Modify|`Compiler/JetCLI/Source/CLI/ProveObligations.jet`, `ProveSolver.jet`|Fixed-width side obligations (and the JetIR front end if B1 = a)|
|Modify|`Compiler/Toolchain/RuntimePack.jet`|Proof-record freshness check (per B2)|
|Modify|`Compiler/JetRuntime/Source/TestProperty.jet`|Per-case watchdog|
|Modify|`Core/UI/Wayland.jet`, `Core/UI/Xkb.jet`|Delete `WireDraws`, `WIRE_FUZZ_SEED`/`ROUNDS`/`NAMES` (the interface names move into the property-test draws of §3.6) and the XKB hand-mutation loop|
|Modify|`Docs/Spec/safety.md`|TCB statement, leaf-table section, ratchet baseline|
|Delete|`os_syscall_forwarded_i64` from the pack|Moved to a compiler-only module, or proven absent by `syscall_table_matches`|

### 5.4 Acceptance tests, cases, goldens, receipts (filter names as the card gives them)

|Criterion|Test / artifact|Must show|
|---|---|---|
|c1, c5|`Tests/Guards/runtime_leaf_contracts_complete.jet`|row ↔ leaf bijection (by reachability), constants only, reissue arity, vDSO/libc rows, every row has a proof record|
|c2|`Compiler/JetRuntime/Tests/SyscallTableMatches.jet` (`syscall_table_matches`)|decoder sweep of every `0F 05`, r10 mapping, pack hash identical across O0/O1/O2/comptime images|
|c3|`Compiler/JetRuntime/Tests/FdModelDifferential.jet` (`fd_model_differential`) + `Docs/Audits/<date>-fd-model-differential-receipt.md`|≥ 1,000,000 sequences, seed, kernel `uname -r`, compiler identity, 0 divergences, the stated sequential-only scope|
|c4|`Tests/Cases/CheckedAlloc/fd_ledger_*.case` (use-after-close, double close, raw close of owned fd, shared write out of range, partial foreign unmap, lying `LISTEN_FDS`, leak at exit) + `Docs/Audits/<date>-checked-alloc-fd-ledger-receipt.md`|each defect stops with its registered code (UI snapshot); full cases/goldens green under `--checked-alloc`|
|c6|`Compiler/JetRuntime/Tests/LeafContractProofs.jet` (`leaf_contract_proofs`)|every record re-proved and certificate-checked; a stale hash fails|
|c7|`Compiler/JetRuntime/Tests/LeafFaultInjection.jet` (`leaf_fault_injection_*`)|EINTR, EAGAIN, ENOMEM, EMSGSIZE, `MSG_CTRUNC` (kernel-produced), ENOSYS per B3; coverage arms listed; cross-thread selector reaches a carrier's entry|
|c8|`wayland_xkb_fuzz` (property tests)|fixed seed and budget, no panic, no watchdog trip, corpus committed|
|c5|`Tests/Guards/unsafe_site_ratchet.jet`; `jet audit foreign` sweep per R9|count ≤ merge-base baseline; audit exit 0 on the named set|
|c9|A post-build `Docs/Audits/<date>-runtime-os-edge-proof-review.md`|attacks the records' assumption lists, the ledger, receipts|
|c10|`leaf_fault_injection_carrier_entry_*` reproducer + the card's case ×20 under load|fails before / passes after; race named from captured siginfo|

### 5.5 Owner ballots (alternatives and trade-offs)

- **B1, c6 "JetIR".**
  - (a) A JetIR obligation front end for leaf bodies: matches the text, costs a second front end to the same solver.
  - (b) Typed-body proofs plus translation validation by `syscall_table_matches`: one front end, but needs the criterion amended by the owner.
  - (c) Both.
  - Workers may not reword c6.
- **B2, c6 "fails the build".**
  - (a) Hash freshness in the pack build plus a solver re-run in the guard: fast, keeps D-WD12 opt-in.
  - (b) The solver in every toolchain build: strongest, slows builds, contradicts D-WD12.
- **B3, minimum supported Linux kernel.** This fixes which rows need ENOSYS handling and which "documented behavior" c3 and c7 test. It is product direction, so it is the owner's call.
- *(Already separate, per the card body):* a default seccomp allowlist. It is not part of this build.

### 5.6 New criteria to attach (the orchestrator attaches them; workers do not write Tower)

|ID|Owning card|Criterion|
|---|---|---|
|R1|`#6701` (contradicts its c4 evidence)|No safe Core path passes a raw fd number. Inherited fds come only from a start-time runtime snapshot. A lying `LISTEN_FDS`/`LISTEN_PID` case closes no runtime- or token-owned fd. The raw `close_fd` import carries the unsafe fact.|
|R2|`#6703` c1|Token generation is bounded. A slot at 2^43−1 is retired. `#Post` token > 0 is proven. A case drives the bound.|
|R3|`#6701` c5|Descriptor and mapping lookups pin the entry for the duration of the syscall or copy (use count). Release waits. A two-thread case cannot observe a reused number.|
|R4|`#6703` c10|A deterministic leaf-injection reproducer, alongside the 20-run.|
|R5|`#6703` (I9)|Every Core API reaching a leaf has a web meaning (sema refusal or host import), swept by a guard.|
|R6|`#6703` c7 (after B3)|ENOSYS rows and injection for leaves newer than the minimum kernel.|
|R7|`#6703` c1|Comptime reissue is allowed only for rows with arity ≤ 5 and the reissue flag, checked by the guard.|
|R8|`#6703` c8|Delete the Wayland LCG and the XKB hand mutation. The property engine gets a per-case watchdog.|
|R9|`#6703` c5|`jet audit foreign` runs over a named entry set (all `Examples/` executables plus runtime test images) with `--keep-going`.|
|R10|`#6703` c4/c7|Hook re-entrancy cases: injection inside allocator growth, inside a signal handler, in a pre-TLS clone child.|
|R11|`#6703` (perf gate)|The hook-off cost is measured on two different syscall-heavy cells and stays below every peer; folding `host_sys_count` into the hook lands only with this proof.|
|R12|`#6976` (owner of `LinuxSyscalls.jet`), cited by `#6703`|One syscall table only: `LinuxSyscalls.jet` is hand-written and guard-checked (D-ONCE-LAW1); its row type carries both `#6976`'s columns and this card's contract columns in one schema; no generated syscall table or generator is added anywhere in the tree.|
|R13|**Missing: no owning card yet** (the orchestrator files it)|The D-UNSAFE-SCOPE1 rename (`#Unsafe` → `#Raw`/`-[Raw]>`) and the deletion of its exemptions have an owning build card with criteria. Today only `#7086`'s body mentions D-UNSAFE-SCOPE1, as a draft ballot. This is the same gap as `#6976`'s N10; one card closes both.|
|R14|`#6703` c4|Every checked-mode ledger violation class stops with its own newly registered code (what/why/fix text, UI snapshot); none reuses E3005.|
