# G4 · Shrinking the unsafe surface beyond memory: one typed syscall table, checked start-up state, and host leaves without per-call regions. Adversarial design review

- Date: 2026-12-14
- Card: Tower #6976 (G4, P1, phase planning). Refs on the card: #6842, #6615, #6851.
- Base: the review worktree at `743ace5c7a0` ("dev: Batch-21…"). Read-only; nothing was built or committed, and nothing was written to Tower.
- Inventory evidence: `jet Tools/Agent/UnsafeRatchet.jet --inventory --root <review worktree>`. It ran from a byte copy of the script in a temp directory (deleted afterwards), on the installed `jet a0.0.47 (b818104241, 2026-12-06)`, and exited 0. That is not a batch compiler. Every count below labeled "live inventory" comes from that run. Every other count comes from `git grep`/`awk` over the same tree; the call-site counts give their exact counting rule in §1.4.
- Governing rulings, read on the board this session:
  - D-UNSAFE-SCOPE1=A: Unsafe→Raw rename; rows are written only, never inferred; `#Raw("reason")` only scrubs; the function-site marker is deleted; the unsafe-globals concurrency exemption is deleted.
  - D-C-CAP-UNSAFE1=A: raw foreign calls carry FFI; expert helpers forward the row and safe facades discharge once.
  - D-HOST-LEAF1=E: the runtime is an ordinary library with Jet names and types and no symbol strings.
  - D-UNSAFE-EFFECT=A, D-MEMRAW-EFFECT1=A, D-FFI-VOUCH1=A, D-CORE-LAYOUT1=A, D-GATE-LAW1=A, D-FREESTAND-PRELUDE1=A, D-ONCE-LAW1=A, D-CRYPTO-SUITE1/API1=A.

## 0. Verdict in one paragraph

The card's direction is right, but three of its criteria, read literally, can be met by **laundering**. That means moving the region into a safe-signature wrapper whose contract is still the caller's.

The live code already does this on a large scale:
- 172 safe-signature functions in `OS/Linux.jet` take raw `I64` addresses and fds.
- 715 `host_sys_*` call sites sit in 73 runtime files, plus 949 direct `os_*_i64` calls in the runtime (counting rules in §1.4).
- 6,002 `rt_text_*` raw word/byte calls sit in 141 runtime files outside the kernel list (§1.4).

The "outside kernel = 0" figure is therefore lexical, not semantic. Build the card, but only with these four changes:

1. **One typed syscall table** is the single source for numbers, argument kinds and per-tier admission. It feeds the OS layer, comptime admission, the web host, perf decoding and the ratchet. Only wrappers whose signature fully encodes the contract (typed fds, bounded byte carriers, value-only operations) are safe. Every address-taking or process-integrity row keeps a Raw row that callers must discharge.
2. **Start-up state** gets a *checked* start-up phase with one vouch. A "once" cell is the wrong fit, because the restart path writes twice. This must land in the same batch as D-UNSAFE-SCOPE1's deletion of the unsafe-globals exemption.
3. **Host leaves**: finish D-HOST-LEAF1=E (596 `#Import(c) … = "symbol"` rows are still in `JetRuntime/Source/Public`). Replace the one real unchecked constructor (`bytes_into_text`, 13 of the 27 Core regions) with a fused checked constructor. Remove gates that guard no memory or type hazard.
4. **Secrets and crypto**: secret custody moves to the existing Secret tag/row. The crypto expert gate goes to its own ballot, as c5 already requires.

Four owner items are listed in §5.4. Do not start the build slices that depend on them before the owner rules.

---

## 1. Grounded current state

### 1.1 Live inventory (installed jet a0.0.47, root = the review worktree @ 743ace5c7a0)

|Measure|Value|
|---|---|
|Regions in inventory scope|1,052: runtime 457, OS layer 256, compiler 134, Core 201, Jetpack 4. The card body says 842. This review did not attribute the delta.|
|Regions with no memory action|642|
|Raw memory outside kernel files|0 (lexical; see F2)|
|Class `other`|**0** in every area|
|syscall|182: OS layer 166; compiler 15 (`Image/Loader.jet` 14, `JetCLI/Source/CLI/SessionSocket.jet:517`); runtime 1 (`JetRuntime/Tests/Fragments.fixture/AllocTests.jet:24`)|
|start-up state|105: runtime 104 (PerfSamples 19, DevState 6, HostStartup 5, …), JetSema Tests 1|
|shared state|90 (PerfSamples 14, Main 11, Scheduler 9, Alloc 7, Sync 4, …)|
|crypto expert|53 (`Core/Crypto/Assurance.jet` 27, Jetc 9, Crypto 6, Expert 5, Jetpack Publication/Sign 3, …)|
|secret owner|28 (`Core/Crypto/Vault.jet` 26, Crypto 2)|
|host leaf|27, Core only|
|process control|34 (Core/Sys 24)|
|CPU 22 · layout view 21 · private carrier 15 · kernel call 52 · DSL hook 4 · ownership 3 · no operation 3 · contract call 2 · unchecked text 1| |
|Regions under `Tests/` paths counted by the inventory|60|
|Ratchet baseline (`Docs/Spec/safety.md:163-240`)|total 1,816 (Compiler 847, Core 201, Docs 7, Examples 51, Jetpack 4, Tests 678, Tools 28); `<!-- memory-kernel:outside 0 -->` at line 242|

Kernel policies in force:
- JetBackend `{OS/Linux.jet, Image/Loader.jet, Image/SessionHost.jet}`
- **JetCLI `{CLI/SessionSocket.jet, CLI/SessionWire.jet}`** (`Compiler/JetCLI/package.jet:34-35`)
- JetRuntime `{RawWords, Alloc, Sync, Thread, Fiber, StackSegment, Fault, Secret, CompilerMapped}` (`Compiler/JetRuntime/package.jet:15`)
- Core `{Mem}`
- Jetpack `embedded.jet`

### 1.2 Criteria evidence at `743ace5c7a0` (none were run)

Each cell is a finding about the tree at that commit, not a work state. "Present" means only that the artifact exists; nothing was run.

|#|Criterion gist|Evidence at 743ace5c7a0|
|---|---|---|
|c1|inventory `other` = 0; a test pins one region per class|`other` = 0 (live run). **No class-pinning test exists**: `Tests/Cases/GuardSelftest/` has only growth/shrink/signal/generated-FFI ratchet cases.|
|c2|one typed wrapper per syscall holds the only region; runtime sites hold none; `os_syscall_i64` grep empty outside the wrapper file; syscall count = distinct syscalls; O0/O1/O2 fragments|Zero production `os_syscall_i64` calls in `Compiler/JetRuntime`. The count does not match: 182 syscall regions vs 162 distinct literal numbers in `Linux.jet`, 15 call-site regions in compiler files, and dynamic-number forwarders. The "wrapper holds the only region" shape is the laundering path (F1).|
|c3|start-up state = 1 via one once-only primitive|105 start-up regions. A primitive exists only as `sync_once_enter/complete` (`Sync.jet:600-614`). The restart path makes "once" the wrong model (F7).|
|c4|Core host-leaf = 0 via the D-HOST-LEAF1=E route|27 Core host-leaf regions; E is not implemented (596 `#Import(c)` rows, F8).|
|c5|every remaining region names an irreducible reason; ratchet falls per commit; crypto expert ballot|No crypto expert ballot exists. 90 shared-state regions fit none of the three named reasons (F7).|
|c6|`core.os` facts computed once in Core; `--filter OS/Facts` on O0/O1/O2|`Tests/Run/OS/Facts.jet` and `.out` present; not run.|
|c7|every runtime fn Core calls is pub with Jet types and a declared row; `Runtime/declared_rows_match` = 0|`Tests/Cases/Runtime/declared_rows_match.case` present (runs `Tools/Agent/RuntimeEffectRows.jet --check`); not run. The public surface is still `#Import(c)` rows, so no runtime fn Core calls has Jet types in the sense of the "Jet types" clause.|
|c8|non-pub runtime fn → ordinary visibility diagnostic; C symbol needs `#Import(c)` in `#Unsafe`; UI snapshots|**Contradicted by a live snapshot**: `Tests/UI/RuntimeInterface/jet_runtime_private_member_is_core_only.{jet,stderr}`. The Core-only privilege is coded at `JetSema/Source/Sema/Liveness.jet:383-386`.|
|c9|delete `IR_RUNTIME_ROUTES`/`route.export`|Present: `JetIR/Source/RuntimeRoutes.jet` (1,054 lines), `BuildEnv.jet:43,52,65,92,160`, `BuildRoutes.jet:6085-6095,8259`, `BuildTypes.jet:3715`, `Lint.jet` (16), `JetIR/Tests/NetworkRouteLegality.jet` (6). Card #6151 is closed as "route tables deleted", but the tables are still in the tree.|
|c10|`EffectScope.jet` has no `#Import(c)`/`#Unsafe`; `jet_authority_covers` gone; 33-row table|Grep: no hits for either in `JetFoundation/Source/Policy/EffectScope.jet` or `Compiler`. The 33-row claim was not verified.|
|c11|core/alloc/hosted layers; `freestanding_missing_layer_*`|`Tests/UI/freestanding_missing_layer_{alloc,hosted}.{jet,stderr}` present; not run.|
|c12|28 regions added since 2026-11-15 reviewed, never blessed|Not reviewed region by region here. §4 rows A1/A3/A13 give the test each of them must pass.|

### 1.3 Findings

**F1: Safe signatures carry caller contracts (precondition laundering).**
- `Compiler/JetBackend/Source/OS/Linux.jet:249-253`: `os_read_i64(fd: I64, buffer: I64, count: I64) -> I64` is a plain safe fn. Its inner region's reason, "read(2) writes at most `count` bytes into the caller's live buffer at `buffer`", states a precondition only the caller can meet.
- `Linux.jet` has 172 such safe-signature fns and 87 `#Unsafe`/`#[Unsafe, FFI(asm)]` fns.
- Worse cases:
  - `os_seccomp_reissue_i64` (`:1259-1263`) is **a safe function that takes a dynamic syscall number and six raw words**. Its one caller is the non-kernel `JetRuntime/Source/ComptimeServe.jet:362`. In effect it is a universal ungated syscall.
  - `os_brk_i64` (`:1226`), `os_setuid_i64` (`:1196`), `os_arch_prctl_i64` (`:403`), `os_prctl_i64` (`:626`), `os_ptrace_i64` (`:494`), `os_process_vm_readv_i64` (`:458`), `os_execve_i64` (`:482`), `os_futex_i64` (`:1178`), `os_mount_i64` (`:656`), `os_ioctl_i64` (`:644`), `os_fcntl_i64` (`:374`) and `os_close_i64` (`:273`) are all safe.
- Only `os_syscall_forwarded_i64` (`:1266-1270`) is honestly `#Unsafe`.
- Non-kernel callers pass computed addresses with no gate:
  - `JetCLI/Source/CLI/Flash.jet:322-331` (`os_rt_sigprocmask_i64`)
  - `JetCLI/Source/CLI/Host.jet:5506` (`os_prctl_i64(PR_SET_PTRACER, -1, …)`, which lets any same-UID process ptrace the compiler; the call site's own comment at `:5504-5505` notes that `PR_SET_PTRACER_ANY` "only relaxes Yama for same-UID tracers")
  - `SessionSocket.jet:551-554` (`os_map`, then `os_read_i64(I64{sig_fd}, I64{buf}, I64{128})`)
  - runtime `HostSyscalls.jet:49-82` (`host_sys_*`, 149 definitions), `CodecEnv.jet:430`, `CompilerFS.jet:314,330`, `CompilerFileLeaves.jet:18,116`, `CompilerHost.jet:157`, `DevState.jet:124`, `FilesPathOps.jet:627`, `FilesWalk.jet:593`
- This conflicts with D-UNSAFE-SCOPE1=A ("internal raw helpers bubble a written `-[Raw]>` row; safe facades scrub once") and with `Docs/Spec/safety.md:36-40`.

**F2: "Outside kernel = 0" is lexical.**
- `JetRuntime/Source/RawWords.jet:10-37` defines `priv rt_text_word/rt_text_store/rt_text_byte/rt_text_put` as safe-signature raw load/store with the region inside. They are called 6,002 times from 141 runtime files outside the kernel list (§1.4), e.g. `HostStartup.jet:143-145,196-216`.
- Every one of those calls is a raw memory action under the meaning of I1. The ratchet does not count any of them, because the region sits in the helper.
- Card #6842 is closed and must not be reopened. Its "one audited chokepoint" holds per region, not per memory action. Card #6976 copies the same pattern for syscalls, so the gap belongs here as a criterion (§5.4).

**F3: Call-site regions on safe wrappers are vestigial but honest.**
- `Image/Loader.jet:1585` (`os_getrandom_i64` into 16 stack bytes), `:2416` (ptrace on own tracee), `:2678`, `:3731` (fork child that allocates nothing), and `SessionSocket.jet:517` (getsockopt into a mapped ucred buffer).
- The compiler does not require these regions, because the callee is safe. The authors still wrote them because the contract is real.
- This is direct evidence that the safe signatures are wrong. The region belongs at the caller, and the caller is the only party that can state it.

**F4: Syscall numbers live in at least seven places.**
1. `Linux.jet:25-129` has ~53 `OS_SYS_*` constants, yet the wrappers use literals: `os_read_i64` passes `I64{0}` while `OS_SYS_READ: 0` sits at `:25`. That gives 162 distinct literals.
2. `JetIR/Source/EvalLink.jet:47`: `IR_EVAL_SYSCALLS: [Int]{9, 10, 11, 15, 28, 202, 231}`. It is checked at `:383`, with dataflow back through `os_*_i64`/`host_sys_*` at `:89-94`.
3. `JetRuntime/Source/ComptimeServe.jet:100-131`: the seccomp BPF program (TSYNC).
4. `JetWeb/Source/Web/Host.jet:2266-2530`: `const SYSCALLS = {…}`, 91 JS rows with aliases. `:1858-1860` returns **silent `-E.NOSYS`** for any number missing from the table.
5. `JetWeb/Source/Web/Wasi.jet` `wasi_emit_syscall_body`.
6. `JetCLI/Source/CLI/Perf/Syscalls.jet` `JetCLIPerfSyscallShape` (strace-style name/argument shapes, e.g. `228 -> jet_cli_perf_shape("clock_gettime", "int addr")`).
7. `Tools/Agent/UnsafeRatchet.jet` numeric regexes: `MEMORY_PATTERNS` (9|10|11|25|28|319), `SIGNAL_REGISTRATION` (13), `SYSCALL_CALL` at `:215`.

D-ONCE-LAW1 ("say it once, with a guard") is violated seven ways.

**F5: Multiplexed syscalls make "safe iff all arguments are values" false.**
- `prctl` (PR_SET_MM rewrites the memory map; PR_SET_PTRACER weakens isolation), `arch_prctl` (ARCH_SET_FS replaces the TLS base under the whole runtime), `fcntl`, `ioctl`, `futex`, `ptrace`, `seccomp`, `personality`, `setuid` (thread-only credential change, `Linux.jet:1196`) and `brk`.
- For each of these, safety depends on the *operation word*, not on argument types. Criterion c2's unit, "one wrapper per Linux syscall", is too coarse for them.

**F6: Fd confusion is a memory hazard in this runtime, not only a correctness bug.**
- Executable and data images are mapped from memfds (`Image/Loader.jet:285-286`; `JetRuntime/Source/CompilerMapped.jet:584,801`; `HostSyscalls.jet:1323`).
- A `write`/`ftruncate`/`fallocate` on a reused fd number can corrupt mapped code or data.
- Core already treats closing a raw fd as a gated POSIX control (`close_fd` in Core/Sys; process-control class, 24 regions). Internally, `os_close_i64(fd: I64)` is safe. The two layers disagree.

**F7: Start-up and shared state depend on an exemption that is already being deleted.**
- `JetSema/Source/Sema/Effects/Checks.jet:2334-2363` (`sema_effect_raw_storage_words`): a global whose every write sits inside `#Unsafe` skips the task and `#Export(c)` concurrency checks.
- `E3219 CThreadTouchesModuleState` (`Compiler/Prelude/Diagnostics.jet:11037-11061`) *advertises* "confine every write inside `#Unsafe`" in `expert_path`, `fix_next` and `fix`.
- D-UNSAFE-SCOPE1=A deletes the exemption. The 195 start-up and shared-state regions therefore stop compiling, or get re-blessed, unless this card supplies the replacement in the same batch.
- "Once" is the wrong model. `HostStartup.jet:11-39` holds the start-up globals (`^host_argc`, …). `jet_rt_host_restart` (`:85`) re-registers them, and `host_arguments_register` replaces them on restart, so the same global is legitimately written twice. The invariant is *phase confinement* (no other runtime thread exists yet), not write-once.
- PerfSamples' 19 regions ("before the timer is armed") guard against a **signal handler** on the same thread, not another thread. That is a compiler-reordering and async-signal hazard, so a different proof applies.
- The 90 shared-state regions ("under a lock", "idempotent install", "once latch") are named by none of c5's three irreducible reasons: raw action in kernel, foreign crossing, ballot-approved expert boundary.

**F8: Host leaves are mostly mis-mechanism, not foreign crossings.**
- `Compiler/JetRuntime/Source/Public/*.jet` binds the runtime's *own* exports with 596 `#Import(c) … = "symbol"` rows. Examples: `Time.jet:26 sleep_ns … = "jet_std_time_sleep_duration_ns"`, `Encoding.jet:25 priv bytes_into_text: fn(bytes: [U8]) -> String = "jet_raw_bytes_into_text_into"`. D-HOST-LEAF1=E is not implemented.
- Core binds these as `jet.runtime.*` (120 bindings in 75 files).
- `Liveness.jet:383-386` and `Prelude/Effects.jet:127-138` give Core a private-member privilege and a "sealed gates" privilege.

The 27 Core host-leaf regions, by callee:

|Callee|Regions|Real hazard?|
|---|---|---|
|`rt.bytes_into_text`|13|**Yes**: unchecked UTF-8 `String` constructor (type-safety precondition)|
|`ip_from_bytes` (net_rt/rt)|3|Length precondition the runtime can check itself|
|`db_rt.job_publish_parts`|2|Carrier assembly; needs the D-CORE-LAYOUT1 struct carrier|
|`sys_rt.getpgid`, `sys_rt.getsid`|2|No: read-only process query|
|`tui_rt.cap_env_bytes`|1|No|
|`db_rt.job_sleep_ms`|1|Determinism, not memory; belongs to `Time.Wait`/world control|
|`rt.spec_fields`, `data_rt.host_path_is_file`|2|No memory hazard found|
|`#Unsafe` fns `map_raw` (`Core/Files/Files.jet:2366`) and `map_write` (`:2391`)|2|Genuine Raw API: a shared mapping that another process can change under a view|
|`mem.__list_capacity` (`Core/Encoding/Stream.jet:804`)|1|Private carrier query; belongs in the Core `Mem` kernel, not the host-leaf class|

**F9: Secret and crypto are double-gated.**
- `Core/Crypto/Vault.jet`: `load<T>` is declared `-[Secret]>` at `:412` and *also* wraps the provider call in `#Unsafe("vault typed load provider boundary")` at `:413`. The Secret row already carries the meaning. `Crypto.jet:335,339` `__secret_view`/`__x25519_secret_view` are priv view producers.
- `Core/Crypto/Assurance.jet:910-924` (pattern repeated): a function marked `#Unsafe` at the declaration *and* an inner `#Unsafe` block in the same body. Under the current rules the body is already a region, so about half of Assurance's 27 regions are redundant. This review did not count the exact number.
- The expert hazard (nonce reuse, raw key custody, password-hash parameter choice) is cryptographic misuse, not memory or type unsafety (`Core/Crypto/Expert.jet:339,423,436,448,460`).

**F10: The Raw cutover has not landed.** `Compiler/Prelude/Markers.jet:65-80` still defines `Unsafe{reason, obligations: ObligationMode}`; the core surface keyword is still `Unsafe`; there is no `Raw` row in `Compiler/JetFoundation/Data/Syntax/`. Every sketch below uses the post-cutover spelling `#Raw`/`-[Raw]>` because that is the ratified form. Slices that land first use today's `#Unsafe` spelling, which converts mechanically (§5.2).

**F11: The inventory classifier is regex over reason text.** Examples: `STARTUP_REASON` at `UnsafeRatchet.jet:272`, `SYSCALL_CALL` at `:215`, `SIGNAL_BOUNDARY` at `:86`. A region can change class by changing its prose. c1's "0 under other" is already met, so the risk now is classes that are *gameable*, not classes that are *missing*.

### 1.4 Call-site counting rules

The three call-site counts used in §0, F2, §3.6, A7 and O3 come from these commands, run at the repository root of the review worktree. Each counts every match (not matching lines) in `Compiler/JetRuntime/Source/` and its subfolders (a git pathspec `*` also matches `/`). Comments are included, but excluding lines whose first non-blank characters are `//` gives the same totals. Definitions are excluded only by the file exclusion named in each row.

|Count|Result|Pattern and exclusion|
|---|---|---|
|`rt_text_*` raw word/byte calls outside the runtime kernel list|6,002 matches in 141 files|`git grep -o -P '\brt_text_(word\|store\|byte\|put)\(' -- 'Compiler/JetRuntime/Source/*.jet'`, dropping the 9 kernel files `RawWords`, `Alloc`, `Sync`, `Thread`, `Fiber`, `StackSegment`, `Fault`, `Secret` and `CompilerMapped` (`Compiler/JetRuntime/package.jet:15`)|
|`host_sys_*` call sites outside `HostSyscalls.jet`|715 matches in 73 files|`git grep -o -P '\bhost_sys_[a-z0-9_]+\(' -- 'Compiler/JetRuntime/Source/*.jet'`, dropping `HostSyscalls.jet`|
|Direct `os_*_i64` calls in the runtime|949 matches in 25 files|`git grep -o -P '\bos_[a-z0-9_]+_i64\(' -- 'Compiler/JetRuntime/Source/*.jet'`, no file dropped (the definitions live in `Compiler/JetBackend/Source/OS/Linux.jet`, outside this path)|

File counts are the number of distinct paths among the matches (pipe the `git grep -o` output through `awk -F: '{f[$1]=1} END {print length(f)}'` after the file exclusion).

---

## 2. Strongest existing solutions

|System|Mechanism|What Jet should take|What Jet should refuse|
|---|---|---|---|
|Linux `arch/x86/entry/syscalls/syscall_64.tbl` → `scripts/syscalltbl.sh` (https://github.com/torvalds/linux/blob/master/arch/x86/entry/syscalls/syscall_64.tbl)|One table per arch; headers and dispatch are derived from it|One table, keyed by name, with a per-arch number column|It carries only numbers, no argument kinds|
|Fuchsia Zircon syscall definitions (`//zircon/vdso/*.fidl` → kazoo/zither; https://fuchsia.dev/fuchsia-src/reference/syscalls)|Each syscall is declared once with typed handles (`handle<vmo>`), buffers (`vector<byte>` with length) and rights. C, Rust and Go bindings plus the vDSO table are generated|**Closest precedent**: argument *kinds* in the table, and every consumer derives from it|Committed generated bindings. D-ONCE-LAW1 ("say it once, with a guard") prefers one hand-written home that a guard proves every consumer follows, or build-time derivation, over committed generated output (§3.2)|
|Go `golang.org/x/sys/unix` (`//sys` lines → `mksyscall.go`, `mkall.sh`; https://pkg.go.dev/golang.org/x/sys/unix)|Signatures written once; wrappers generated per OS/arch; `[]byte` buffers are bounds-safe|Byte-slice buffers remove the address+length pair|`uintptr`/`unsafe.Pointer` escape hatches on a safe signature|
|rustix (https://docs.rs/rustix) + Rust I/O safety RFC 3128 (https://rust-lang.github.io/rfcs/3128-io-safety.html)|`read(fd: impl AsFd, buf: &mut [u8])`; `OwnedFd`/`BorrowedFd`; one safe function **per operation** for multiplexed calls (e.g. `rustix::thread::set_no_new_privs` instead of raw `prctl`); RFC 3128 cites memory-mapped files as the reason fd confusion is unsafe|Typed fds; per-operation facades; I/O safety as a memory-safety argument|Nothing major|
|Rust `unsafe_op_in_unsafe_fn` (2024 edition; https://doc.rust-lang.org/edition-guide/rust-2024/unsafe-op-in-unsafe-fn.html) and the Nomicon "Working with Unsafe" (https://doc.rust-lang.org/nomicon/working-with-unsafe.html)|An unsafe fn states a caller contract; its body still scopes each discharge; soundness can rest on *module privacy*|Privacy as a soundness boundary is a real, accepted technique, and it is the honest model for `RawWords.jet` (§3.6)|Treating privacy as automatic. Rust needs the contract written as `unsafe fn` or a `// SAFETY` invariant of the module|
|Rust `std::sync::OnceLock`/`LazyLock`; Go `sync.Once`; C++ magic statics|Interior-mutable, thread-safe one-time initialization|A cheap read path (one acquire load, which compiles to a plain load on x86-64 TSO)|"Once" semantics for state the restart path rewrites (F7)|
|Swift SE-0412, strict concurrency for global variables (https://github.com/apple/swift-evolution/blob/main/proposals/0412-strict-concurrency-for-global-variables.md)|Mutable globals must be isolated, immutable, or `nonisolated(unsafe)` (per-declaration escape)|Confirms that the escape belongs *on the state's declaration or phase*, not at each write|Per-declaration escapes would make the start-up count about one per global, not 1 (fails c3)|
|Zig `std.os.linux` (raw `usize` syscalls) over `std.posix` (typed errors)|Two layers: raw and typed|The layering|There is no safety boundary at all; the raw layer is callable from anywhere|
|seL4 (https://sel4.systems/Info/Docs/seL4-manual-latest.pdf)|Every kernel object is reached through a typed capability; syscalls take capability pointers, never raw authority|Typed handles as the authority unit|Not applicable inside a monolithic-kernel host|
|Roc platforms (https://www.roc-lang.org/platforms)|Application code reaches the host only through typed platform functions|Agrees with D-HOST-LEAF1=E: the runtime is a typed library|Nothing|
|OCaml `external` + `Unix.file_descr`|Typed but trusted C stubs; abstract fd type|An abstract fd type|An unchecked `external` declaration acts as an implicit vouch (contrast D-FFI-VOUCH1)|

Consensus: (a) one declarative table with argument *kinds*; (b) typed fds and bounded byte buffers make most I/O safe; (c) multiplexed calls get per-operation safe functions; (d) address-space and process-integrity calls stay raw and are scoped at the caller; (e) global-state escapes attach to the state or phase, not to each write.

---

## 3. Unified architecture

### 3.1 Governing rule (single mechanism, I1/I8)

> A function may present a safe signature **only if its parameter types encode the whole contract**. A contract the types cannot encode becomes a written Raw row that bubbles to the first caller that can state the fact, and that caller scrubs once with the reason.

This is D-UNSAFE-SCOPE1=A applied without exceptions. It rules out the "wrapper holds the only region; call sites hold none" reading of c2 for every row whose arguments include an address, an untyped fd, or a process-integrity operation (§5.4, owner item O1).

### 3.2 The typed syscall table (the single source)

New file `Compiler/JetBackend/Source/OS/LinuxSyscalls.jet`: data only, one row per Linux x86-64 syscall the toolchain *names*. That covers the runtime, loader, perf decoding and web emulation, so perf's strace-style decoding of foreign syscalls fits in the same table. Illustrative only; the spelling must be checked against `Compiler/JetFoundation/Data/Syntax/` at build time:

```jet
SysArg: enum { Value, Fd, OwnedFd, InBytes, OutBytes, Length, Path, Address }
SysUse: enum { Typed, Operations, Raw, Traced }
SysWeb: enum { Emulated, Unsupported }

LinuxSyscall: struct {
    number: I64,
    name: String,
    args: [SysArg],
    use: SysUse,
    comptime: Bool,
    web: SysWeb,
}

LINUX_SYSCALLS: [LinuxSyscall]{
    LinuxSyscall{number: 0, name: "read", args: [.Fd, .OutBytes, .Length], use: .Typed, comptime: false, web: .Emulated},
    LinuxSyscall{number: 9, name: "mmap", args: [.Address, .Length, .Value, .Value, .Fd, .Value], use: .Raw, comptime: true, web: .Emulated},
    LinuxSyscall{number: 157, name: "prctl", args: [.Value, .Value, .Value, .Value, .Value], use: .Operations, comptime: false, web: .Unsupported},
}
```

What each `use` value means:
- **`.Typed`**: one safe typed wrapper holds the row's single scrub.
- **`.Operations`** (multiplexed: prctl, fcntl, ioctl, futex, ptrace, arch_prctl, seccomp): one Raw wrapper, plus one safe facade *per vetted operation*. For example, a facade that sets no-new-privs holds a scrub. A facade that sets the ptracer to any process is **not** safe and stays Raw.
- **`.Raw`** (mmap, munmap, mprotect, mremap, madvise, brk, clone/clone3, execve, rt_sigaction, sigaltstack, sigreturn, process_vm_readv/writev, membarrier, setuid family, mount, unshare, personality, close/dup on raw fds): the wrapper's row is `-[Raw]>`. It holds no scrub, and its caller (a kernel file) scrubs with the provenance reason.
- **`.Traced`**: named only for perf and strace decoding; never called.

Consumers, every one derived from the table and proved by one guard:

|Consumer|Today|After|
|---|---|---|
|`OS/Linux.jet` wrappers|literal numbers (`I64{0}`) plus ~53 `OS_SYS_*` constants|each wrapper references its row's constant; no numeric literal reaches `os_syscall_i64`|
|`JetIR/Source/EvalLink.jet:47` `IR_EVAL_SYSCALLS`|hand list|rows with `comptime: true`|
|`JetRuntime/Source/ComptimeServe.jet:100-131` seccomp program|hand-built|admits exactly the `comptime: true` rows plus the cookie reissue|
|`JetWeb/Source/Web/Host.jet:2266` `SYSCALLS`|91 JS rows keyed by number; silent `NOSYS`|JS handlers keyed by **name**; the number map is emitted at build from the table; every row the runtime reaches is `.Emulated` or an explicit `.Unsupported` with a registered refusal (§3.7)|
|`JetWeb/Source/Web/Wasi.jet` bridge|own switch|reads the table|
|`JetCLI/Source/CLI/Perf/Syscalls.jet` shapes|own table|shape strings derived from `args`|
|`Tools/Agent/UnsafeRatchet.jet` `MEMORY_PATTERNS`, `SIGNAL_REGISTRATION`, `SYSCALL_CALL`|numeric regexes|reads `use: .Raw` rows by name|

No wrappers are generated or committed. The wrappers stay hand-written, and the guard proves:
- each `.Typed`/`.Raw` row has exactly one wrapper;
- the wrapper uses the row constant;
- `.Typed` wrappers have no `I64` address or fd parameter;
- `.Raw` wrappers carry the Raw row;
- every consumer reads the table.

This is the **only** syscall table in the design. The runtime-OS-edge review of `#6703` (`2026-12-14-runtime-os-edge-review.md` §3.1) defers to this file and policy: it adds its leaf-contract columns (arity, argument roles bound to their length arguments, documented errno sets, injection class, tier notes) and rows for the non-number leaves (the asm leaves, the vDSO call, libc spawn) to the same row type, and proposes no generated table or generator. The shared row schema is one criterion (N2, and `#6703`'s R12), so the two cards never ship two row types.

### 3.3 Wrapper layers

|Layer|Where|Row|Scrubs|
|---|---|---|---|
|L0 machine leaf: `os_syscall_i64` (`Linux.jet:1407`) plus the stack-borrowing asm leaves. After `#6703`'s door split, the asm leaf is `os_syscall_raw_i64` and `os_syscall_i64` becomes a Jet door that keeps the same function-level `#Unsafe` duty (later a written `-[Raw]>` row) and never scrubs it|`OS/Linux.jet`, `priv` to the OS module|FFI (Raw)|foreign ABI vouch, once|
|L1 raw row wrappers, one per `.Raw`/`.Operations` row|`OS/Linux.jet`|`-[Raw]>`|none|
|L2 typed facades, one per `.Typed` row or vetted operation|`OS/Linux.jet`|safe|one each|
|Counted host layer `host_sys_*`|`JetRuntime/Source/HostSyscalls.jet`|same as the facade it wraps|none; perf counting only|

The dynamic forwarders `os_seccomp_reissue_i64` and `os_syscall_forwarded_i64` are **L1 Raw**. Their callers, `ComptimeServe.jet:362` and `Loader.jet:2570`, become kernel scrubs with the "words came from the trapped thread's own registers; filter admits only with cookie" reason. That reason already exists at `Linux.jet:1260`; it just sits on the wrong side.

### 3.4 Typed carriers (bootstrap-safe)

- `Fd`: a single-`I64` borrowed handle. `OwnedFd`: `#!Copy`, consumed by close. Both are plain structs, so they need no allocation. That keeps them usable on the bootstrap path, where `Linux.jet:6-10` forbids exact `Int` (bignum recursion).
- A runtime byte carrier: an owned `{address, capacity}` block, minted and freed only inside the kernel's `Alloc.jet` (the analog of `Vec<u8>` plus `&mut [u8]`). An L2 `read` takes `^carrier` plus an offset and bounds-checks `offset + count <= capacity` once.
- The carrier is **not** `Copy`. A copyable `{address, len}` pair would reintroduce use-after-free (A6).
- Fork children (`Loader.jet:3731`), signal handlers and the allocator bootstrap keep using L1 with kernel scrubs. Drops that run after fork or inside a handler are refused by construction, because those paths never hold an `OwnedFd`.

### 3.5 Start-up and shared state

Recommended option **S1, a checked start-up phase**, replacing `sema_effect_raw_storage_words` (`Checks.jet:2334-2363`):

- A module global is a *start-up word* when sema proves that every write is reachable only from the call tree of the **one** start-up entry. Signal-handler installation points and thread-creation calls end the phase on every path.
- Reads are unrestricted, because thread creation (`clone`) is a full barrier.
- The only vouch is on the start-up entry's foreign ABI: "the C host enters once before it starts any thread that calls into Jet". It is a D-UNSAFE-SCOPE1 foreign-ABI scrub, so the count is 1.
- The C entry points `jet_rt_main`, `jet_rt_host_env_init`, `jet_rt_host_arguments`, `jet_rt_host_restart` and the others fold into one entry with a restart mode. That is a greenfield ABI cutover in `Image/Object.jet` and the C embedding docs.
- At run time the entry asserts that the runtime thread registry count is 1. That turns the remaining promise into a checked fact for runtime-created threads. Only foreign host threads stay vouched.
- Signal-published words (PerfSamples) are **not** start-up words. They become atomic words in `Sync.jet`, published with release semantics *before* the arming syscall. This requires L0 to be modeled as a memory-clobbering call (A10).
- Shared state (90 regions) uses `Shared{…}` where it is cold. Where it is hot, it uses a lock-tied cell in kernel `Sync.jet` that holds the data behind its lock (the `Mutex<T>` shape), so writers hold no region.
- E3219's `expert_path`/`fix_next`/`fix` drop "confine every write inside `#Unsafe`" and gain "write it only during start-up". Same code, same meaning (I4 allows a text change; the snapshot is re-blessed with a reason).

Rejected options:
- **S2**, a runtime-only once word with interior mutability: needs a declaration-derived thread-safety fact that Jet does not have (`Prelude/Facts.jet:271` `Sendability` is proved by ownership only), and it does not model restart.
- **S3**, a per-declaration vouch in the style of Swift's `nonisolated(unsafe)`: gives about one vouch per global and fails c3.

S1 changes what a vouch on an export *means*. That is an owner gate (O2).

### 3.6 Raw-contract helpers that remain (`RawWords.jet` and kin)

The 6,002 `rt_text_*` calls (§1.4) cannot be typed within this card. Making every runtime caller carry a written `-[Raw]>` row would churn about 140 files and does not raise assurance. The honest options:
- **(a)** declare the runtime package one audit unit, with priv raw-contract helpers confined to kernel files and callers confined to the package by a guard (Rust module-privacy soundness at package scale; I1's "vetted runtime internals");
- **(b)** written Raw rows everywhere;
- **(c)** replace the helpers with typed `rt_ptr<Layout>` views, a multi-card effort under #6842's successor.

This conflicts with D-UNSAFE-SCOPE1's "facades scrub once", so it is owner item O3. Whatever the ruling, the inventory must **report** raw-contract helper call sites outside the kernel as a ratcheted metric. Then "outside 0" stops overstating safety.

JetCLI's kernel files (`SessionSocket.jet`, `SessionWire.jet`) and its non-kernel raw calls (`Flash.jet`, `Host.jet:5506`) move onto L2 facades. JetCLI then leaves the kernel list. Cross-package export of L1 from `jet_backend` is refused by the guard, so only the runtime and the loader see L1.

### 3.7 Host leaves (c4, c7–c9)

- **Finish E.** Each `Public/*.jet` `#Import(c) [priv] name: fn… = "symbol"` row becomes an ordinary `pub` Jet function in the runtime package that calls its implementation directly. No symbol strings remain. Then:
  - `IR_RUNTIME_ROUTES`/`route.export` lose their last consumer and are deleted (c9);
  - `Liveness.jet:383-386` and the Core-only snapshot `Tests/UI/RuntimeInterface/jet_runtime_private_member_is_core_only` are deleted, and a non-pub reference gets the ordinary visibility diagnostic (c8);
  - `Prelude/Effects.jet:127-138` "Core's gates are sealed" is deleted (D-GATE-LAW1, D-CORE-LAYOUT1).
- **Unchecked UTF-8.** `bytes_into_text` is replaced by one fused runtime constructor, `text_from_utf8(bytes: [U8]) -> String?`. It validates while it takes ownership of the bytes, so it costs one pass, not validate-then-construct. The 13 Core sites lose their regions, and Core's own UTF-8 prechecks before them are deleted, so the total work goes down.
- **Gates that guard nothing.** `getpgid`, `getsid` and `cap_env_bytes` lose their gates. `job_sleep_ms` routes through `Time.Wait` and world control. `ip_from_bytes` checks length (4/16) in the runtime. `job_publish_parts` becomes a D-CORE-LAYOUT1 struct carrier.
- **Genuine Raw APIs** such as `map_raw`/`map_write` (`Files.jet:2366,2391`) keep a written `-[Raw]>` row. That is a ballot-approved expert boundary, not a host leaf, and the inventory reclassifies it. `Stream.jet:804` (`mem.__list_capacity`) moves behind a Core `Mem` kernel accessor.

### 3.8 Secrets and crypto (c5)

- **Secret custody** uses the existing mechanism: the `-[Secret]>` row (already on `Vault.jet:412` and others) plus the Secret tag's scrub. The `#Unsafe("… provider boundary")` blocks and the `__secret_view` regions are deleted. Under I8, a second mechanism for the same meaning has to go.
- **Crypto expert** goes to owner item O4, with these alternatives:
  - (A) keep it under Raw (conflates misuse with memory unsafety);
  - (B) a deniable expert effect leaf under D-GATE-LAW1;
  - (C) the import of `core.crypto.expert` is the opt-in, with no gate.
- Whatever O4 decides, the redundant inner blocks inside already-gated functions (`Assurance.jet:913,922,…`) are deleted now. That is a pure shrink with no change in meaning.

### 3.9 Tiers and invariants

- **I9.** One Jet source per wrapper is compiled at O0, O1 and O2, and comptime runs the same native code under the derived seccomp filter, with no interpreter. Web runs the same Jet calling `web_host_syscall` (`JetWeb/Source/Web/Leaf.jet:314`), with handlers keyed by table name.
- **Web `.Unsupported` rows.** A Core API that reaches such a row on the web target is refused in sema through the c11 layer and target capability, with a registered code. The runtime must not return `-ENOSYS` where native would succeed (I3, I9).
- **I2.** The table is data; the backend never decides admission.
- **I3.** Raw rows are checked in sema; codegen only lowers.
- **I4.** New guards are guards, not diagnostics. The only diagnostic change is E3219's text plus its snapshot (and S1's phase diagnostic, if O2 adopts one with a new code).
- **I5.** No user-visible feature is added, unless O2 or O4 creates one, in which case it needs an example with goldens.
- **I6.** No new dependencies.
- **I7.** No new syntax, unless O2 or O4 rules otherwise.
- **Performance.**
  - Typed wrappers must inline at O1/O2 to the same `syscall` sequence. `Fd` must travel in a register. One AsmParity/CodegenCeiling cell plus a second program are required (AGENTS: general root fix).
  - O0 adds at most one call per syscall, which is negligible next to the cost of the syscall.
  - S1 costs nothing at run time; atomic publication is a plain store plus a compiler fence on x86-64.
  - Compile time grows only by the table itself, a few hundred constant rows.

---

## 4. Attack matrix

|#|Attack|Verdict|Mitigation|
|---|---|---|---|
|A1|Laundering: wrap a raw call in a safe fn and count one region|**Live today** (F1, F2)|§3.1 rule; guard: `.Typed` wrappers have no `I64` address/fd parameter, `.Raw` wrappers carry the Raw row; c12 regions are checked against the same rule|
|A2|`os_seccomp_reissue_i64` used as a universal syscall|**Live** (`Linux.jet:1259`, safe)|Make it L1 Raw; only kernel callers; guard asserts no safe signature takes a dynamic syscall number|
|A3|Value-only multiplexed call breaks the process (`prctl PR_SET_MM`, `arch_prctl ARCH_SET_FS`, `PR_SET_PTRACER -1`)|**Live** (`JetCLI/Host.jet:5506`)|`.Operations` rows: Raw wrapper plus per-operation safe facades; c2's count metric is per (syscall, safe operation), owner item O1|
|A4|Fd reuse corrupts a memfd mapping|Real (F6)|`Fd`/`OwnedFd`; raw-fd close/dup are Raw|
|A5|`brk`/`setuid` called safely desync the allocator or credentials|Live (`:1226`, `:1196`)|`.Raw` rows|
|A6|A copyable `{address, len}` carrier hides use-after-free|Design risk|Carrier is `#!Copy`, kernel-minted and kernel-freed; never `Copy`|
|A7|"Outside kernel 0" overstates safety|**True** (6,002 + 715 + 949 call sites, §1.4)|New ratcheted metric; owner item O3 decides the boundary|
|A8|JetCLI kernel-list sprawl (any package can declare itself kernel)|Live (`JetCLI/package.jet:35`)|JetCLI uses L2 only and leaves the kernel list; a guard limits kernel lists to the memory-kernel packages|
|A9|Comptime admission drifts from the runtime's actual syscalls|Live (hand list `EvalLink.jet:47` vs the BPF program)|Both derived from `comptime: true` rows; the eval receipt stays byte-identical before and after (regression proof)|
|A10|O2 moves a global store across `os_syscall_i64` (no memory clobber in the asm template; not verified)|**Unverified risk**|Model L0 as reading and writing all memory; IR test: a store before an arming syscall is not sunk past it at O2|
|A11|Web silently returns `-ENOSYS` where native succeeds|Live (`Host.jet:1860`)|Explicit `.Unsupported` rows plus a sema refusal on the web target|
|A12|Bootstrap: typed wrappers pull in `Int` or allocation and recurse|Real constraint (`Linux.jet:6-10`)|`I64`-only struct carriers; bootstrap paths use L1; seed staging in §5.2|
|A13|Reason-text regex games the inventory class|Live (F11)|c1 pin test with seeded misclassification; table-driven syscall class; c12 review uses the semantic rule, not the class name|
|A14|Start-up vouch abused: a "start-up" write reached from a task|Covered by S1|Sema reachability proof; a write outside the phase gets E3219 as today|
|A15|Restart writes start-up words twice|Real (`HostStartup.jet:85`)|Restart is a mode of the one entry; the thread-count assertion re-runs|
|A16|Signal handler reads a half-published word|Real (PerfSamples)|Atomic release publish in `Sync.jet` before arming; A10 fence|
|A17|Perf counting drifts (`host_sys_*` vs uncounted `os_*` exceptions)|Latent|Counted rows derived from the table; guard enforces a 1:1 counted wrapper|
|A18|Raw-row churn across the runtime from written-only rows|Real if O3 = (b)|O3 = (a) with a guard, or the typed carriers in (c); no inference (D-UNSAFE-SCOPE1)|
|A19|The two cutovers churn twice: this card and the D-UNSAFE-SCOPE1 Raw rename (no owning build card yet, N10)|Real|Sequencing in §5.2; the S1 slice lands in the same batch as the exemption deletion|
|A20|Crypto/secret gates "shrink" by moving to another unchecked spelling|Risk|Secrets go to the existing Secret row/scrub; crypto waits on O4; no reclassification without a ballot|
|A21|Host-leaf count reaches 0 by renaming the class|Risk|c4 counts Core `jet.runtime` calls inside *any* gate; unchecked constructors are removed, not reclassified|

---

## 5. Verdict and binding cutover

**Verdict:** build, in the slices below. Slices that depend on O1–O4 do not start before the owner rules. Each landing must lower the ratchet. A slice whose net effect raises it (the honest Raw scrubs in Slice B) must name the moved regions on the card log.

### 5.1 Files

|Action|Path|Slice|
|---|---|---|
|Add|`Compiler/JetBackend/Source/OS/LinuxSyscalls.jet` (table)|A|
|Add|`Tests/Guards/syscall_table.jet` (consumer, wrapper and signature guard)|A|
|Add|`Tests/Cases/GuardSelftest/unsafe_inventory_pins_each_class.case` plus fixture (c1)|A|
|Modify|`Compiler/JetBackend/Source/OS/Linux.jet` (row constants; L0 `priv`; forwarders → Raw; L1/L2 split; `Fd`/`OwnedFd`)|A, B|
|Modify|`Compiler/JetIR/Source/EvalLink.jet` (delete `IR_EVAL_SYSCALLS` hand list)|A|
|Modify|`Compiler/JetRuntime/Source/ComptimeServe.jet` (derived BPF; reissue caller scrub)|A|
|Modify|`Compiler/JetWeb/Source/Web/Host.jet`, `Compiler/JetWeb/Source/Web/Wasi.jet` (name-keyed dispatch; explicit unsupported rows)|A|
|Modify|`Compiler/JetCLI/Source/CLI/Perf/Syscalls.jet` (derived shapes)|A|
|Modify|`Tools/Agent/UnsafeRatchet.jet` (table-driven syscall class; raw-contract helper call-site metric)|A|
|Modify|`Compiler/JetRuntime/Source/HostSyscalls.jet` and its 73 calling files (typed carriers)|B|
|Modify|`Compiler/JetRuntime/Source/Alloc.jet` (byte carrier mint/free)|B|
|Modify|`Compiler/JetCLI/Source/CLI/{SessionSocket,SessionWire,Flash,Host}.jet`, `Compiler/JetCLI/package.jet` (leave kernel list)|B|
|Modify|`Compiler/JetBackend/Source/Image/Loader.jet` (call-site scrubs on L1 rows)|B|
|Modify|`Compiler/JetSema/Source/Sema/Effects/Checks.jet:2334-2363` (S1 replaces the raw-word exemption)|C1 (stage 1)|
|Modify|`Compiler/Prelude/Diagnostics.jet:11037-11061` (E3219 text) plus its UI snapshot|C1|
|Modify|`Compiler/JetRuntime/Source/{HostStartup,PerfSamples,DevState,Main,Scheduler,Sync,…}.jet` (105 + 90 regions)|C2 (stage 2)|
|Modify|`Compiler/JetBackend/Source/Image/Object.jet` plus the C embedding docs (one start-up entry)|C2|
|Modify|`Compiler/JetRuntime/Source/Public/*.jet` (596 rows → pub Jet fns)|D|
|Delete|`Compiler/JetIR/Source/RuntimeRoutes.jet`; `route.export` uses in `BuildEnv/BuildRoutes/BuildTypes/Lint.jet`; `JetIR/Tests/NetworkRouteLegality.jet` route rows|D|
|Delete|`Liveness.jet:383-386` Core privilege; `Tests/UI/RuntimeInterface/jet_runtime_private_member_is_core_only.{jet,stderr}`|D|
|Modify|`Compiler/Prelude/Effects.jet:127-138` (no sealed-Core exemption)|D|
|Modify|Core host-leaf sites, all 27: `Core/Encoding/{Stream,CSV,CBORStream,XMLEngine}.jet`, `Core/Jobs/Jobs.jet:668,986,1004`, `Core/Net/Net.jet:1314,1414`, `Core/Sys/Sys.jet:1865,1877`, `Core/Process/Process.jet:624`, `Core/DB/Query.jet:282`, `Core/Files/Data.jet:329`, `Core/HTTP/Client.jet:1123`, `Core/TUI/TUI.jet:116`, `Core/Testing/Testing.jet:2049`|D|
|Modify|`Core/Crypto/{Vault,Crypto,Assurance,Jetc,Expert}.jet`|E (Assurance double gates immediately; the rest after O4)|
|Modify|`Docs/Spec/safety.md` (ratchet rows; new metric line), `Docs/Spec/spec.md`, `Docs/Spec/Reference/` (one start-up entry; Raw-row wrappers)|every slice|

### 5.2 Bootstrap staging and sequencing

1. **A and B** need no new language feature. They land on the current seed using today's `#Unsafe` fn spelling for L1. D-UNSAFE-SCOPE1's rename converts that mechanically to `-[Raw]>`.
2. **C** is two-stage:
   - C1 lands sema's start-up-phase rule *alongside* the old exemption, and the seed is cut from it.
   - C2 migrates the runtime and deletes the exemption **in the same batch as D-UNSAFE-SCOPE1's exemption deletion**, which has no owning build card yet (N10). Neither card may delete it alone.
3. **D** lands after the seed can compile `pub` runtime functions called from Core without `#Import(c)`. That may need one seed hop.
4. **E** follows O4.

### 5.3 Acceptance proofs

The commands follow AGENTS' "targeted close gate". Record the compiler identity on each one.

- `jet test Tests/Guards` (new `syscall_table` guard; seeded-violation self-tests: a safe wrapper with an `I64` address parameter, a numeric literal reaching `os_syscall_i64`, a safe dynamic-number syscall).
- `Tests/Guards --filter unsafe` (c12 profile command), plus the c1 class pin case.
- Runtime fragment cases at O0/O1/O2 (c2): `jet test Compiler --profile cases --filter Runtime/`.
- `jet test Compiler --profile golden --filter OS/Facts` at O0/O1/O2 (c6).
- `Tests/Cases/Runtime/declared_rows_match.case` reports 0 differences (c7).
- UI snapshots:
  - non-pub runtime member → ordinary visibility diagnostic (c8);
  - E3219 re-blessed text;
  - calling an L1 Raw wrapper without a scrub → the existing unsafe-call diagnostic.
- Golden at O0/O1/O2 after the route deletion (c9).
- Web tier: the `OS/Facts` golden plus one runtime I/O example on the web target; a sema refusal snapshot for an `.Unsupported` row.
- Comptime: the eval-link receipt is byte-identical before and after Slice A.
- IR test for A10 (a store is not sunk across L0 at O2).
- Perf: an AsmParity/CodegenCeiling cell showing a typed `read` lowers to the same instructions as the raw form, plus a second program.
- Repo-wide `jet check --keep-going`; `jet Tools/Agent/LaneCheck.jet`; the ratchet falls on every commit, or moved regions are named.

### 5.4 Owner items and missing criteria (the orchestrator files them; this review rewords nothing)

|ID|Kind|Question|
|---|---|---|
|O1|Owner question / criterion amendment|c2 says "one typed wrapper per syscall holds the only region; call sites hold none". That reading conflicts with D-UNSAFE-SCOPE1=A for address-taking and process-integrity rows, and with per-operation facades for multiplexed syscalls. The owner must confirm the per-row kind split (§3.2) and the count unit, (syscall, safe operation).|
|O2|Ballot|Start-up state: S1 (checked phase plus one vouch on the single start-up entry, recommended), S2 (once word with interior mutability) or S3 (per-declaration vouch). Edge cases: restart, foreign host threads, signal-published words, user packages with `#Export(c)` init.|
|O3|Ballot|Raw-contract helpers that remain (`RawWords.jet`, 6,002 call sites outside the kernel, §1.4): (a) package audit unit with a guard, (b) Raw rows everywhere, (c) typed layout views.|
|O4|Ballot (already required by c5)|Crypto expert gate: (A) Raw, (B) deniable expert effect leaf, (C) import-only opt-in.|
|N1|Criterion|No safe-signature function takes a dynamic syscall number or a raw address. `os_seccomp_reissue_i64` and the forwarders are Raw, and so is the `os_syscall_i64` door after `#6703`'s split (it keeps its function-level duty and never scrubs it).|
|N2|Criterion|One syscall table, `Compiler/JetBackend/Source/OS/LinuxSyscalls.jet`, hand-written and guard-checked (D-ONCE-LAW1), with no generated table or generator anywhere in the tree; EvalLink, seccomp, web Host/Wasi, perf shapes, ratchet patterns and `#6703`'s leaf contracts derive from it, and `#6703`'s contract columns share its one row schema (guard). Same criterion as `#6703`'s R12.|
|N3|Criterion|The inventory reports raw-contract helper call sites outside the kernel as a ratcheted metric. This is the honest completion of the closed #6842's chokepoint claim, filed here because #6842 must not be reopened.|
|N4|Criterion|JetCLI leaves the kernel list; `jet_backend` does not export L1 wrappers beyond the runtime and the loader.|
|N5|Criterion|Every runtime-reached row is web-emulated or refused in sema; no silent `-ENOSYS`.|
|N6|Criterion|E3219 fix text and snapshot no longer offer `#Unsafe` confinement.|
|N7|Criterion|The unsafe-globals exemption is deleted in one batch shared with the D-UNSAFE-SCOPE1 build card that N10 asks for. The 90 shared-state regions become `Shared`/kernel lock cells, or each names a c5 reason.|
|N8|Criterion|A10 compiler-fence test for L0 at O2.|
|N9|Criterion (on #6151's successor, or here)|`IR_RUNTIME_ROUTES` still exists although #6151 closed as deleted. c9 already carries it; record the cause commit when it is found.|
|N10|Missing criterion (the orchestrator files it)|The D-UNSAFE-SCOPE1 rename and exemption deletion has an owning build card. `#7086` is the 2026-12-03 ballot-drafts card ("Pragmatism & Proximal Failures — Design Decisions"); its criteria contain no build or exemption-deletion row for D-UNSAFE-SCOPE1, so sequencing on it binds to nothing. This is the same gap as `#6703`'s R13; one card closes both.|
