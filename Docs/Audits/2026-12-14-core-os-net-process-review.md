# Design Review and Cutover Plan: OS, Net and Process Core APIs (#6880, every open criterion, `UnixStream.write_some` c33 in depth)

- **Date:** 2026-12-14
- **Base:** `dev@743ace5c7a0`
- **Reviewer role:** principal systems-library architect, pre-build design review
- **Card:** #6880. Its Tower title is *"Core names, modules and prelude follow the ratified contracts: one name, one owner, one prelude"*. Epoch G3, phase `ready`, kind `feature`, P2, tags `core`/`naming`. The brief calls the card "OS/Net/Process Core APIs". On Tower the card is broader: 33 criteria, 31 of them open (c6 and c14 are met). This review covers all 31. It goes deep on the OS, net, process and files criteria (c1, c3, c4, c10, c25, c26, c30, c31, c32, c33) and gives shorter design notes on the collection and prelude criteria.

## Verdict

**GO for c33 now, as one small, self-contained build unit (brief W1).** **CONDITIONAL GO for the rest, in three waves.** Three gates stand in the way:

1. **Most of the card's proofs cannot fail today on the property they claim.**
   - Seven criteria name `jet Tools/Agent/CoreSurfaceLedger.jet --check` as their proof: c1, c18, c20, c22, c25, c27 and c29.
   - The ledger's `--check` runs five validators: `validate_surfaces`, `validate_rows`, `validate_owners`, `validate_coverage` and `validate_core_api_gate` (`Tools/Agent/CoreSurfaceLedger.jet:5036-5043`).
   - None of them detects an alias pair, a bodiless row, an unowned foundation member or a Jet-owned dispatcher row.
   - So "exits 0" proves nothing about those criteria. Under AGENTS.md *Honest evidence*, they cannot close until the gates exist (brief W2). That makes W2 the largest Pareto gain on the card, because it unblocks seven criteria.
2. **One owner ballot the card depends on does not exist, and it must sit inside two ratified rulings.**
   - c26 cites `D-ENV-RAW-BYTES1`, but `node Tools/Tower/tower.mjs decision show D-ENV-RAW-BYTES1` returns "no decision D-ENV-RAW-BYTES1".
   - D-ENV-MUTATE1=A and D-EFF-ENV-SNAPSHOT1=A already govern non-Unicode environment values: `vars()` fails the whole snapshot, the raw before-user snapshot is preserved, and children inherit the logical Jet table. B1 (§7) settles only the raw-byte read and write API inside those rulings.
   - The `tasks → task` rename needs no collision ballot once the `core.tasks.timeout` sleep alias is deleted (F17). B3 (§7) is optional: it is posted only if the owner rejects keeping the ratified `task` alias.
3. **The module renames (c3) touch 3,946 `core.files` references in 2,728 files, plus 1–144 compiler-coded module strings per module (F18).**
   - They must run in a quiet window, one rename per commit, after a precursor commit and a seed-compatibility probe (§4.3, brief W7).
   - Run alongside other work, they would conflict with every in-flight worker.

What the tree already does better than the card says. Each item is **(needs run)** before anyone marks a criterion met:

| Criterion | What the tree already has |
|---|---|
| c8 | The criterion's own `git grep` prints nothing. |
| c10 | The prelude trio and `Examples/Basics/PreludeFiles.jet` exist. |
| c23 | No `core.units.from` row remains. |
| c32 | The guard exists, and a static scan finds only `@` inside strings and typed literals. |
| c31 | `dispatcher_row` and `RuntimeStopExports` are gone, and `Examples/Systems/Runtime/OneCallPerCoreModule.jet` exists. |

## Evidence method

**Static reading only.** I ran no `jet test`, `jet check`, build, ledger or guard, so no criterion below is *proven* met; each such claim is marked **(needs run)**. No compiler identity is recorded because no compiler ran. The evidence is:

- source read in this session at `dev@743ace5c7a0`;
- `git grep`, `git log -S` and `awk`/`perl` counts over tracked files;
- read-only `node Tools/Tower/tower.mjs card show 6880 --json` and `decision show|list` output.

Peer systems in §1 are cited from their published documentation, with no network.

Files read: `Core/Net/{Net,TLS}.jet`, `Core/Sys/Sys.jet`, `Core/Process/Process.jet`, `Core/Files/{Files,Path}.jet`, `Compiler/JetRuntime/Source/{NetUnix,NetHandleRoutes}.jet`, `Compiler/JetRuntime/Source/Public/{Net,Sys}.jet`, `Compiler/JetFoundation/Source/Registry/{RuntimeCExports,RuntimeInterface}.jet`, `Compiler/Prelude/{Core.rows,Core/prelude.jet,Markers.jet,Diagnostics.jet}`, `Compiler/JetFoundation/Source/Syntax/Spellings.jet`, `Compiler/JetParser/Source/Parser/{Expressions,Statements}.jet` (the `task` surface), `Tools/Agent/CoreSurfaceLedger.jet`, `Tests/Guards/core_constant_names.jet`, `Tests/Cases/Net/{tcp_write_short_count_reaches_the_caller,stream_lifecycle_is_one_law_on_tcp_unix_and_tls}.case` with their fixtures, `Tests/Cases/EnvOverlay/raw_non_unicode_value_survives_child_snapshot_and_vars_fails_whole_snapshot.case`, `Tests/known-failing.tsv`, `Docs/Spec/Reference/core-library.md` §Importing, and the Tower decisions D-CORE-MODULE-MAP1, D-CORE-ONE-NAME1, D-CORE-PRELUDE2, D-NAME-ALIAS1, D-CORE-SPELLING1, D-NET-IO-WRITER1, D-NET-DUPLEX1, D-SYS-SET-ERROR1 and D-CORE-PROCBYTES1.

Also read: the `FOREIGN_*` rows in `Compiler/JetFoundation/Data/Syntax/{EffectsSurface,MathLayout,CoreSurface}.jet`, `Compiler/JetSema/Source/Sema/Calls/Methods.jet`, `Compiler/JetSema/Source/Sema/Expressions/MethodRoutes.jet`, `Compiler/JetSema/Source/Sema/TargetSurfaces.jet`, `Core/Tasks/Tasks.jet`, `Core/Time/Time.jet`, `Core/HTTP/Client.jet`, `Tools/Agent/{CoreSourceRows,RuntimeGenerators}.jet`, and the ratified decisions D-ENV-MUTATE1, D-EFF-ENV-SNAPSHOT1 and D-LANGNS-NAME1. Every count in this review states the command that produced it.

**Locators may shift.** Line numbers are at the base. A pending tree for the #7030 effect provider traits, not yet on `dev`, adds an `effects: core.effects` import at `Net.jet:14` and `Process.jet:15` and moves resolve and `run` onto the `core.effects` provider traits; there, `Process.jet:1478` is a doc line. Workers re-anchor every locator by symbol, never by line number.

## 0. Live-code findings

| # | Finding | Where |
|---|---|---|
| F1 | `TCPStream.write_some`, `TCPWriteHalf.write_some`, `TLSStream.write_some` and `TLSWriteHalf.write_some` are all `#MustUse ... -> Int IOError!`. `UnixStream` and `UnixWriteHalf` have **no** partial write; their only byte write is `Writer.write_bytes` (write-all). | `Core/Net/Net.jet:244`, `:466`, `:703-844`, `:904-965`; `Core/Net/TLS.jet:232`, `:455` |
| F2 | The TCP runtime has one write loop for both meanings: `net_tcp_write_result(..., all: Bool, output, ...)` publishes the first count when `all` is false. The Unix runtime has only the write-all loop (`net_unix_write_all`) over a per-slice helper, and no count-returning export. | `Compiler/JetRuntime/Source/NetHandleRoutes.jet:454-490`; `Compiler/JetRuntime/Source/NetUnix.jet:132-193` |
| F3 | Unix keeps two runtime routes per operation. `unix_read_bytes` and `unix_write_all_bytes` serve the whole stream; `unix_*_deadline(..., C_NO_CALL_DEADLINE_NS)` serve the halves and the stream's own `read_into`. `unix_write` (text) and `unix_set_timeout` have **no Core caller**. D-NET-IO-WRITER1 (technical) asks for "one byte implementation per transport ... Remove obsolete per-call deadline/set_timeout surfaces". | `Core/Net/Net.jet:776`, `:794`, `:812`, `:876`, `:896`, `:947`, `:969`; `Compiler/JetRuntime/Source/Public/Net.jet:153-184` |
| F4 | Socket writes use `MSG_NOSIGNAL`, so a write to a closed peer is an `EPIPE` error, never a process-wide SIGPIPE. | `Compiler/JetRuntime/Source/HostSockets.jet:229-230`; `NetUnix.jet:281` |
| F5 | `ProcessStdin.write_some` is a partial write returning `Int IOError!`, but it is **not** `#MustUse` and it takes `self`, not `^self`. That breaks parity with every socket partial write. | `Core/Process/Process.jet:1478` |
| F6 | `FileWriter.write_all(bytes)` and `FileWriter.Writer.write_bytes(bytes)` have the same body, `rt.writer_write_all(^self, bytes)!`: one alias pair. | `Core/Files/Files.jet:1154`, `:1178-1180` |
| F7 | Three names for "this process's ID": `sys.pid → getpid()`, `sys.getpid`, and `process.current_pid → core.sys.getpid()`. Their effect rows match only by accident (`-[Env]>`). | `Core/Sys/Sys.jet:1201`, `:1208`; `Core/Process/Process.jet:661` |
| F8 | The working directory has four homes: `sys.current_dir` / `sys.set_current_dir`, `files.cwd → sys.current_dir()`, `path.cwd()` (a `Path`-typed getter that forwards to `files.cwd()`), and `process.cwd(spec, path)`. The last is **not** a getter: it is a `ProcessSpec` builder that duplicates the `spec.cwd(path)` method. D-CORE-MODULE-MAP1=A's ratified code spells the getter `process.cwd()`. | `Core/Sys/Sys.jet:407`; `Core/Files/Files.jet:4691`; `Core/Files/Path.jet:277-278`; `Core/Process/Process.jet:669` |
| F9 | The environment has two homes. `sys.{get,set,unset,vars,environment}` (`-[Env.Read]>` / `-[Env.Replace]>`) sit beside `process.env_get → core.sys.get` and `process.env_keys → core.sys.vars`, whose effect row is the broader `-[Env]>`. Process also carries the builder twins `process.env(spec,k,v)` and `process.env_set(spec,k,v)`, which duplicate `spec.env`, plus `arg` and `args_extend`, which duplicate spec methods. Those builder twins have **0 callers** (`git grep` for `process.(cwd\|env\|env_set\|arg\|args_extend)(`). | `Core/Sys/Sys.jet:117-170`; `Core/Process/Process.jet:607-687`, `:1718`, `:1726` |
| F10 | Exit has five spellings: `process.exit`, `process.exit_unmapped`, `process.fail`, `sys.stop → process_api.exit` (effect row `-[Env, Exec]>`, not `-[Exec.Exit]>`) and `sys.exitcode(code) -> code` (the identity function). | `Core/Process/Process.jet:727`, `:747`, `:795`; `Core/Sys/Sys.jet:1303`, `:1929` |
| F11 | Arguments have three spellings: `process.args()` (without the program), `args.raw_argv()` (with it) and the compiler-provided `process.argv` export. | `Core/Process/Process.jet:496`; `Core/Args/Args.jet:2035`; `Compiler/Prelude/Core.rows` (`module core.process`) |
| F12 | A one-line pass-through scan over `Core/{Sys,Process,Net,Files}` finds **46 candidate public→public alias pairs**: Sys 5, Process 3, Net/IP 2, Net/URL 9, Files 22, Path 5. The scan matches bodies that only forward their own parameters, and it excludes forwards to `priv *_impl`. Many of the names are peer spellings: Python's `rmtree`, `makedirs`, `copyfile`, `gettempdir`, `normpath`, `scandir`, `urlparse`, `urlsplit`, `urlunparse`, `urlunsplit`, `urlencode`, `unquote`, `parse_qs`, `getstatusoutput` and `list2cmdline`; Node's `readdir`; Julia's `joinpath`; POSIX's `getpid`, `getuid` and `gethostname`. **Every one is exported** (checked against `Core.rows`). The scan did not cover `Core/Tasks`, where `tasks.timeout` is a further alias (F17); W2's gate covers every Core module. | the scan in §2.1 |
| F13 | `files.lstat` is documented as "the same description as `stat`; neither follows a final link" and forwards to `stat(path)` with the default `links` policy. So it is an alias, not a no-follow variant. | `Core/Files/Files.jet:2714`, `:2742-2752` |
| F14 | Module cycles: `core.sys` depends on `core.process`, `core.net` and `core.files`; `core.process` on `core.files`; `core.files` on `core.process` and `core.sys`; `core.net` on `core.sys`. The edges sys→process (`sys.stop`), sys→net (`sys.hostname → net.gethostname`) and process→sys (the env and pid forwarders) exist **only because of aliases**. | `Compiler/Prelude/Core.rows` (`depends_on` of the four modules) |
| F15 | The raw env seam is half built. The runtime already reads raw bytes (`env_value: fn(name: String) -> [U8]?` and `env_columns() -> [[U8]]`), but it can only *write* `String` (`env_set: fn(name: String, value: String)`). The pending case is `refused: core-sys-raw-env`, and its `Tests/known-failing.tsv:267` row is owned by #6933. | `Compiler/JetRuntime/Source/Public/Sys.jet:21-35`; `Tests/Cases/EnvOverlay/raw_non_unicode_value_survives_child_snapshot_and_vars_fails_whole_snapshot.case:1-10` |
| F16 | `core.cli` already exists (`Core/CLI/CLI.jet`, 2,044 lines) and depends on `core.args`. So "args to cli" (c3) is a **merge** of `Core/Args/{Args,Layers}.jet` into `Core/CLI/`, not a rename. | `Compiler/Prelude/Core.rows` (`module core.cli ... depends_on [core.args, core.process, core.term]`) |
| F17 | `task` is a contextual word. `task {`, `task ^^name` and `task.timeout(` parse as the language's spawn and deadline surfaces; followed by any other `.member`, `task` is an ordinary name. `core.tasks.timeout` is **not** a deadline: it is documented as "Waits for `delay` to elapse before returning", and its body is `recv(core.tasks.after(delay, 0))`, so it duplicates `time.sleep` and is a c1 alias. It has 3 callers, all tests, plus a conformance corpus entry. Once it is deleted, no `core.task` member collides with the language surface. | `Compiler/JetParser/Source/Parser/Expressions.jet:2225-2245`; the `task` registry rows in `Compiler/JetFoundation/Data/Syntax/EffectsSurface.jet:78-85`; `Core/Tasks/Tasks.jet:502-508`; `Core/Time/Time.jet:93`; callers in `Tests/Cases/Effects/TasksBlockingLeafTimeWait/{denied,rows}.jet` and `Tests/Cases/TaskStateTiers/WaitingLeafCoversEveryBlockingTaskCall.fixture/main.jet`; `Tests/Conformance/Corpus/Core/Tasks/timeout.jet` |
| F18 | Compiler-coded module-identity strings: `"core.units…"` 144, `"core.files…"` 47, `"core.collections…"` 16, `"core.tasks…"` 15, `"core.testing…"` 13, `"core.args…"` 8, `"core.jobs…"` 1, `"core.sync…"` 1 (occurrences of the quoted prefix in `Compiler/**/*.jet`). The admitted seed contains the old strings. | `git grep -o -h '"core\.<module>' -- 'Compiler/**/*.jet' \| wc -l` at base |
| F19 | A foreign-spelling row set already exists, but nothing teaches from it. `Compiler/JetFoundation/Data/Syntax/` declares 65 `FOREIGN_*` rows: `EffectsSurface.jet` 27 (including the group "M10: foreign spellings of common Core/library habits", `eprintln`, `open`, `getenv` and `os`, at :183-190), `MathLayout.jet` 36 and `CoreSurface.jet` 2. No Compiler source outside `Data/Syntax/` names one (`git grep -w`), and none carries a Jet target. `Compiler/JetFoundation/Tests/Registry/RegistryCoverage.jet:105` says "Jet teaches no foreign spelling", and `#Test("no_row_teaches_a_foreign_spelling")` (:109) asserts that no `Jet.Foreign*` diagnostic row exists outside the FFI rows. D-CORE-ONE-NAME1=A asks for "one table [that] maps each foreign spelling to the Jet spelling, and one diagnostic [that] reports it with a structured fix". E0311 (`UnknownMethod`) already has `structured_fix: .SuggestedSourceEdit`. The ballot's stale technical text also names E0037–E0040 and a "28-row FOREIGN_METHOD_ALIASES table"; neither exists (`git grep -E 'E003[7-9]\|E0040'` and `git grep FOREIGN_METHOD_ALIASES` over `Compiler`, `Core` and `Docs/Spec` print nothing). | `Compiler/Prelude/Diagnostics.jet:3731-3755`; `Compiler/JetFoundation/Data/Syntax/` |
| F20 | The prelude is `Compiler/Prelude/Core/prelude.jet`, not a Core module, and a second registry, `Intrinsics.rows:95 bare_names core.files { Path, read_file, write_file, file_exists }`, repeats its file trio. Ambient `print`, `panic`, `assert` and the rest are "listed rather than declared" in a comment. | `Compiler/Prelude/Core/prelude.jet:1-45`; `Compiler/Prelude/Intrinsics.rows:95` |
| F21 | Criterion texts that point at things that do not exist. c31's proof greps `Compiler/Prelude/Core.jet`, but the file is `Core.rows`, so the grep passes vacuously. c25 lists an "email" module, but no Core email module exists. c26's proof filter `Sys/env_raw_bytes` names a case directory that does not exist; `Tests/Cases/Sys/` is absent. c11 names `core.lang`; the tree has `core.compiler.lang`. | `Core.rows` module list; `Tests/Cases` listing |
| F22 | Foundation dispatcher rows: `dispatcher_row` appears 0 times under `Compiler/Prelude/`, and `Core.rows` carries only `module`, `source_module`, `format_row`, `bootstrap`, `root_types`, `namespace_only`, `toolchain_only` and `error_types` lines. The OS modules reach the runtime only through `use rt: jet.runtime.<module>` aliases (Net 5, Sys 3, Process 4, Files 6), with no `#Import(c)` in Core. | `Compiler/Prelude/Core.rows`; the `use` blocks of the four modules |

## 1. Strongest existing solutions

| Problem | Peer solution | What Jet should take | What Jet should refuse |
|---|---|---|---|
| A partial write whose count must be used (c33) | **Rust** `std::io::Write::write` returns a short `usize`, and `write_all` loops; Clippy's `unused_io_amount` lint flags a dropped count. **Python** `socket.send` (partial) vs `sendall`. **Tokio** `AsyncWriteExt::write` vs `write_all`. **Go** `io.Writer.Write` must return a non-nil error when `n < len(p)`, so Go has no partial write in the contract. | Rust/Python's split into two verbs, with the count enforced by the type system (`#MustUse`, E0419) rather than a lint. Jet already does this for TCP and TLS. | Go's "short count is an error" for sockets: it hides back-pressure from callers that implement their own framing. |
| Who owns cwd, env, pid, args and exit (c4) | **Node** `process.cwd()`, `process.env`, `process.pid`, `process.argv`, `process.exit()`: exactly the ratified D-CORE-MODULE-MAP1=A map. **Rust** splits them between `std::env` (`current_dir`, `vars`, `args`) and `std::process` (`id`, `exit`). **Go** puts everything in `os`. | Node's single owner, with Jet's effect rows kept per operation (`Env.Read`, `Env.Replace`, `Exec.Args`, `Exec.Exit`). | Rust's split, which is the duplication the ballot removed. |
| Non-Unicode environment (c26) | **Rust** `std::env::var_os` → `OsString`, plus `OsStrExt::from_bytes`/`as_bytes` on Unix. **Python** `os.environb`/`os.getenvb`, unavailable when `os.supports_bytes_environ` is false (Windows). **Go** strings are bytes, so nothing is needed. | Rust's bytes-in/bytes-out at the boundary, and Python's honest "unsupported on Windows" flag, as one ballot option. | Python's dual mapping objects (`environ` and `environb`): two live views of one table. |
| Teaching foreign names (c1, c2) | **rustc** `#[rustc_confusables("push_back", "put", "append")]` on `Vec::push`. The compiler suggests the real name, and nothing is aliased. **Elm** names the right function in its errors. | rustc's model: the foreign spelling is a table row that only feeds a diagnostic fix (`fix_edits`) and never resolves. | Python-style compatibility aliases (what Core ships today in F12). |
| Singular module names (c3) | Go (`os`, `strings` — mixed), Rust (`std::collections` — plural). There is no consensus; the decision is ratified, so it is not argued here. | — | — |

## 2. Criterion-by-criterion state and design

Legend: **open**, the work is missing. **open/proof-gap**, the criterion's proof cannot fail on its claim today. **candidate**, the tree looks done but the proof was not run here **(needs run)**. **blocked**, an owner gate stands in the way.

| c | State | Evidence (base) | Design / owner brief |
|---|---|---|---|
| c1 | open/proof-gap | F6, F7, F9-F13; the ledger has no alias gate | §2.1; W2 (gate), W4, W5 |
| c2 | open | F19: the `FOREIGN_*` rows exist but teach nothing; no `fix_edits` row | §2.2; W3 |
| c3 | open | old directories present (`Collections Files Jobs Tasks Units Testing Args Sync TUI`); F16-F18; `tasks → task` follows the F17 deletion (B3 only if the owner rejects the ratified alias) | §4.3; W7 |
| c4 | open, partly blocked on B2 | F7-F11, F14; no `Tests/Guards/*core_module_owners*`; `Session` has two exporters, `core.auth` and `core.http.client` (`Core/HTTP/Client.jet:327`, `Core.rows:196`); `app` still exists | §2.3; W2 (guard), W4, W5, W6 |
| c5 | candidate | `Tests/Guards/core_spelling.jet` exists | run the proof in the batch |
| c7 | open | collections, outside the OS scope | §5 |
| c8 | candidate | the criterion's `git grep` prints nothing at base | run `--filter Basics/` on the batch |
| c9 | open | F20 | §5 |
| c10 | candidate | `prelude.jet:41-43`; `Examples/Basics/PreludeFiles.jet` shows the effect rows | run `--filter Basics/PreludeFiles` on O0/O1/O2; the duplicate registry goes with c9 |
| c11 | open | `core.lang` absent (F21); D-LANGNS-NAME1=A binds (§5); `Tests/Guards/CoreDeclarations/core_declarations.jet` exists | §5 |
| c12 | open | `reactive.unsubscribe`/`is_active` exported; no `core.text.combinators` module row | §5 |
| c13, c15, c16, c17 | open | `sema_collection_method_*` still in `Compiler/JetFoundation/Source/Collections.jet` (12), `JetSema/.../Calls/Collections.jet` (9) and others | §5 |
| c18 | open/proof-gap | no ledger gate for the Set decline rows | §5 |
| c19 | open | `Core/Collections/Set.jet` has 19 `#Test`s; one per public function is not verified | §5 |
| c20, c22 | open/proof-gap | F22 (no dispatcher rows), but no ledger gate | W2 |
| c21, c24, c28 | run-only | the proofs are `jet test --profile core`, `jet fmt --check Core` and `jet check Core` | batch verification |
| c23 | candidate | no `core.units.from` in `Compiler/Prelude` or the Registry | run `--filter Units/from` |
| c25 | open/proof-gap | F22; "email" is absent (F21) | W2 gate; F21 to the orchestrator |
| c26 | **blocked (B1)** | F15; the ballot is missing | §2.4; W6 |
| c27, c29 | open/proof-gap | same gate gap | W2 |
| c30 | candidate, proof weaker than claim | c30 names five primitive families: `ascii_lower`, hex digits, UTF-8 validity, JSON escaping and checked arithmetic. Its `git grep -c` proof checks names only. `^ascii_lower: fn` matches only `Core/Text/Runtime/KernelUnicodeString.jet:330`, but `Core/Text/HTML.jet:783` keeps a private `html_ascii_lower` copy under another name, so the proof passes while the duplication survives. This review censused only the `ascii_lower` family. | W2 extends `Tests/Guards/duplicate_helpers.jet` to compare bodies, not names, across all five families; until that census runs, the other four families are an open gap on c30 |
| c31 | candidate, vacuous proof path | F21, F22; the example exists | the orchestrator corrects the proof path (F21) and runs `Runtime/OneCallPerCoreModule` |
| c32 | candidate | `Tests/Guards/core_constant_names.jet` exists; a static scan finds 8 `@` hits, all in strings or typed literals (`Browser.jet:3129`, `Vault.jet:34,326`, `Prepare.jet:2994`, `URL.jet:1664-1665`, `Service.jet:610,5311`) | run `--filter core_constant_names` |
| c33 | **open, GO** | F1-F4 | §3; W1 |

### 2.1 One name per operation in the OS modules (c1)

**Rule.** Rules for the gate (W2):

- A public Core function is an **alias** when either of these holds:
  - its body is a single call that forwards exactly its own parameters to another *public* Core function, directly or through a module alias; or
  - its body is token-identical to another public function's body, which is the "two public functions with one body" check from D-CORE-ONE-NAME1's technical note.
- A forward to a `priv` implementation (`*_impl`) is not an alias.
- Method-level pairs count the same way. F6 is the example.

**Kept-name policy.** Within the approved scope, the worker decides by these rules:

1. Keep a name the ratified ballots spell (`process.cwd()`, `process.pid()`).
2. Otherwise keep the name with the most callers, unless it is a peer-language spelling (§2.2).
3. When two names have different effect rows, the narrower row wins and becomes the kept function's row (F7, F9, F10).
4. Record each kept family in `Docs/Spec/Reference/core-library.md`; the criterion requires it. Generated sections are never hand-edited, but no generator writes this list today: `Tools/Agent/CoreSourceRows.jet` generates only the collection-operation tables (`OPERATIONS_DOC_PATH` at `CoreSourceRows.jet:83`; the generated block at `core-library.md:117-120`). W2 therefore adds a generated kept-name section to `CoreSourceRows.jet`, fed from the alias gate's census.

**Measured OS alias set (F12), the starting census.** W2's gate is authoritative; this list is not exhaustive:

- **Sys:** `pid → getpid`, `sysname → name`, `machine → arch`, `stop → process.exit`, `hostname → net.gethostname`.
- **Process:** `current_pid`, `env_get`, `env_keys` (forward to sys); `capture` and `run_spec` share one body (`spec.run()!`); `check_call` forwards to `spec.run_checked()`; `status_ok` and `failed` restate `receipt.success`; the builder twins `arg`, `args_extend`, `cwd(spec,…)`, `env(spec,…)` and `env_set(spec,…)` have 0 callers.
- **Net:**
  - Free functions that duplicate methods: `tcp_accept`, `tcp_close`, `tcp_ready`, `unix_accept`, `unix_read`, `unix_close`.
  - Three receive spellings: `udp_recv_from`, `udp_receive` and `UDPSocket.receive`.
  - Peer spellings: `gethostname`, `gethostbyname`, `gethostbyaddr`, `getservbyname`, `getservbyport`, `create_connection`, `create_server`, `addressfamily`.
  - IP aliases: `network_last → network_broadcast`, `is_shared → is_carrier_grade_nat`.
- **URL:** `geturl`, `urlunparse`, `urlunsplit → unparse`; `urlparse`, `urlsplit → parse`; `urlencode`, `query → encode_query`; `unquote → percent_decode`; `parse_qs → parse_qsl`.
- **Files:** `lstat`, `is_absolute`, `cwd`, `relocate`, `replace`, `relativeto`, `chmod`, `copyfile`, `cp`, `joinpath`, `scandir`, `readdir`, `gettempdir`, `normpath`, `move`, `rmtree`, `makedirs`, `createdirectory`, `glob_recursive`, `realpath`, `topath`, `tmpdir`, and `FileWriter.write_all`.
- **Path:** `path → of`, `resolve_pure → collapse`, `absolute → resolve`, `is_relative_to → is_within`, `show → path_text`, and `cwd → files.cwd` (F8; W4 deletes it with `files.cwd`).
- **Tasks:** `timeout → time.sleep` (F17; outside F12's four-module scan).

**Attack: "some of these are not aliases."**
- `files.replace → relocate → rename` is a two-hop alias, so the gate must follow chains.
- `url.query → encode_query` may be a deliberate builder name. The gate reports it; the worker decides and records the kept name.
- `getuid` is *not* an alias of `user_ids().real`: one cannot fail and the other returns `IOError!`. The gate must not flag it. It is still a POSIX spelling, so B2 settles its Jet name (§7).

**Second-order gain.** Deleting `sys.stop`, `sys.hostname → net.gethostname` (move the body to sys) and the process→sys forwarders removes the sys↔process and sys↔net cycles (F14). I recommend an attached structural criterion: `core.sys`, `core.process`, `core.files` and `core.net` form an acyclic `depends_on` graph, read from `Core.rows` (§6, P9).

### 2.2 Foreign spellings are taught, never aliased (c1, c2)

There is one row set (F19), and it already exists: the `FOREIGN_*` rows in `Compiler/JetFoundation/Data/Syntax/`. A second table such as `Registry/ForeignSpellings.jet` beside them would give one meaning two mechanisms (I8), so W3 extends the existing rows:

- Each teaching row gains a Jet target (`jet_spelling`) and a scope (`receiver_or_module`). Rows that stay pure rejections, such as `private`, `unsafe` and the math-layout spellings, keep no target. The exact row shape is W3's implementation choice, constrained to one row set.
- Sema's unknown-name, unknown-method and unknown-module-member paths read those rows and emit one `fix_edits` edit. The E0311 sites are `Compiler/JetSema/Source/Sema/Calls/Methods.jet:2794` and `Compiler/JetSema/Source/Sema/Expressions/MethodRoutes.jet:156` (the generic "isn't a method on this value") and `Compiler/JetSema/Source/Sema/Calls/Resolution.jet:230` (a method called as a function). This review did not locate the unknown-module-member code; W3 locates it before editing. E0037–E0040 do not exist (F19).
- No row ever resolves a call; that is the I8 property.
- `#Test("no_row_teaches_a_foreign_spelling")` (`RegistryCoverage.jet:109`) is **inverted**, not edited, because its premise "Jet teaches no foreign spelling" becomes false. Its replacement asserts that every row with a Jet target is reachable from the fix path and that no row resolves.
- If the owner prefers a separate table, the only alternative is to move every `FOREIGN_*` row into it and delete the Data/Syntax rows in the same commit. The two must never coexist.

**Which retired names get a row.** The card says "no alias or teaching row for the retired name", and the ballot says foreign names are taught. Both hold under one deterministic rule:

- A row exists only for a spelling that appears in a **recorded peer surface**: the ledger's competitor tables, such as `Docs/Spec/Reference/python-surface.json`.
- Jet-invented duplicates (`current_pid`, `relocate`, `topath`, `createdirectory`, `env_keys`) get no row; they produce the ordinary unknown-name diagnostic (greenfield).
- W3's registry test enforces the rule: every row's `(peer, spelling)` must be present in a recorded surface.

The c2 targets `xs.sorted()` and `(0..<8).to_list()` are method rows in the same table, so c2 and the OS deletions share one mechanism.

### 2.3 One owner per job (c4)

Target owners after the cutover:

| Job | Owner and kept name | Retired |
|---|---|---|
| working directory | `process.cwd() -[FS, Env]> String IOError!` (ratified spelling); setter named by B2 | `sys.current_dir`, `sys.set_current_dir`, `files.cwd`, `path.cwd` (callers convert the `String` result to a `Path` themselves), the builder `process.cwd(spec, path)` (0 callers; `spec.cwd(path)` stays) |
| process ID | `process.pid() -[Env]> Int` (ratified spelling) | `sys.pid`, `sys.getpid`, `process.current_pid` |
| environment | `process.*` family named by B2; effect rows `Env.Read` / `Env.Replace` | `sys.{get,set,unset,vars,environment}`, `process.env_get`, `process.env_keys` (forwarders), the builder twins `process.env(spec,…)` and `process.env_set(spec,…)` |
| arguments | `process.args()`, plus one with-program form named by B2 if one is needed | `args.raw_argv` (or the `process.argv` intrinsic export; B2 picks one) |
| exit | `process.exit`, `process.fail`, `process.exit_unmapped` | `sys.stop`, `sys.exitcode`, `sys.success` (1 caller) |
| session | `auth.Session`. D-CORE-MODULE-MAP1 says "Session lives in three modules … moves to auth". | `core.http.client` also declares and exports a `Session` (`Core/HTTP/Client.jet:327`, `Core.rows:196`). W5 decides whether it is the same concept (move it to `core.auth` and migrate) or a different one (rename it and record why). The c4 guard flags it until then. |
| app | folds away (D-CORE-MODULE-MAP1=A; may touch D-APP-UNIFY1, per the ballot's own note) | the `app` module |

**Caller volume at base.** Command, per spelling, over every tracked file except the Tower store: `git grep -o -h -P '\b<spelling>\b' -- ':!Tools/Tower/.tower' | wc -l` for occurrences, and the same with `-l` for files. Whole-word matching excludes longer names such as `sys.get_or`. These counts are a floor, because calls through other module aliases (`os.`, `env.`, `cli_sys.`) are not counted.

| Spelling | Occurrences | Files |
|---|---|---|
| `sys.get` | 596 | 303 |
| `sys.set` | 112 | 41 |
| `sys.unset` | 51 | 33 |
| `sys.vars` | 16 | 14 |
| `sys.environment` | 23 | 23 |
| `sys.current_dir` | 43 | 35 |
| `sys.set_current_dir` | 20 | 13 |
| `sys.pid` | 164 | 98 |
| `sys.getpid` | 32 | 24 |
| `process.current_pid` | 73 | 55 |
| `process.env_get` | 131 | 52 |
| `process.env_nonempty` | 200 | 36 |
| `process.env_get_or` | 40 | 27 |
| `files.cwd` | 128 | 99 |

An independent count without word boundaries (`git grep -c`, summed) gives higher numbers, for example 738 for `sys.get`, 189 for `sys.pid`, 172 for `process.current_pid`, 213 for `files.cwd` and 59 for `sys.current_dir`, because it also counts longer names. The migration lane is sized by re-running the whole-word command at lane start. By the same command, `core.files` has 3,946 references in 2,728 files (about 4,470 if the Tower store is included).

Module aliases vary (`sys:` 524, `cli_sys:` 62, `env:` 54, `os:` 42), so the throwaway migration tool must resolve aliases per file, not by regex on `sys.`.

**Attack: "the guard as worded flags legitimate names."**
- c4's proof wording is "a guard lists any export carried by two modules". Read literally, it flags 310 export names at base, including `parse` in 21 encoding and format modules.
- The guard therefore needs a definition: an export that forwards to another module's export (§2.1), or a ratified job's kept name (table above) exported by a module other than its owner.
- That definition is a proof-wording question for the orchestrator (P6). I do not narrow it here.

### 2.4 Raw-byte environment (c26) — needs ballot B1

**Existing law.** Two ratified rulings already govern non-Unicode environment values, and c26 works inside them:

- D-ENV-MUTATE1=A: "add `vars() -> [String] ? EnvError` … Any non-Unicode name or value fails the whole snapshot".
- D-EFF-ENV-SNAPSHOT1=A: "Preserve the raw before-user snapshot … D-ENV-MUTATE1=A remains law … Child processes inherit the logical Jet table".

The pending case name, `raw_non_unicode_value_survives_child_snapshot_and_vars_fails_whole_snapshot`, follows that law. B1 decides only the raw-byte read and write API; it does not reopen the whole-snapshot rule.

The runtime half exists (F15). The missing pieces are:

- a raw **write** export;
- a public read and write surface;
- a raw `ProcessSpec` overlay, because the pending case injects raw bytes into a child;
- a provider method on the `Env` effect trait, so fakes and replays cover bytes (`Core/Effects/Providers.jet:662`).

The ballot must settle the options and edge cases in §7 B1. My recommendation is **B1-B**: `String | [U8]` unions on inputs, following the `Path | String` precedent in `core.files`, plus one raw reader and one raw entry list.

There are two proofs: create `Tests/Cases/Sys/env_raw_bytes.case` (the criterion's filter), and flip `Tests/Cases/EnvOverlay/raw_non_unicode_…case` from `refused:` to a real pass. Removing `Tests/known-failing.tsv:267` needs that passing run, and its owner #6933 must be told.

## 3. c33 in depth: `#MustUse UnixStream.write_some`

### 3.1 Contract

```jet
UnixStream: struct {
    /// Writes once and returns the count of `bytes` the stream took, which
    /// may be short of `bytes.len()`. The caller writes the rest, so the
    /// count may not be dropped; `write_bytes` writes everything.
    #MustUse write_some: fn(^self, bytes: [U8]) -[Net, Time.Wait]> Int IOError! {
        rt.unix_write_bytes(self, bytes) !! return Err(__io_error(err, .Write))
    }
}

UnixWriteHalf: struct {
    /// Writes once; the count taken, as `UnixStream.write_some`.
    #MustUse write_some: fn(^self, bytes: [U8]) -[Net, Time.Wait]> Int IOError! {
        socket: self.stream.guard_read()
        rt.unix_write_bytes(socket.value, bytes) !! return Err(__io_error(err, .Write))
    }
}
```

The receiver, effect row, result and error mapping match `TCPStream.write_some` (`Net.jet:244`) and `TCPWriteHalf.write_some` (`Net.jet:466`) token for token, apart from the runtime leaf name. Both methods carry doc examples in the TCP style, which are I5's executable docs, with the Unix scratch-directory preamble that the neighbouring Unix docs use (`Net.jet:709-716`).

**Scope note.** The criterion names `UnixStream.write_some` only. Shipping it without the half would recreate on Unix the asymmetry that c33 removes between Unix and TCP/TLS (I8). I therefore put `UnixWriteHalf.write_some` in W1 and ask the orchestrator to attach it as a criterion (P1). A worker cannot widen a criterion, but the code is identical and lives in the same file.

### 3.2 Runtime: one loop for both meanings

- `Compiler/JetRuntime/Source/Public/Net.jet` gains:
  `#Import(c) priv unix_write_bytes: fn(stream: UnixStream, data: [U8]) -[Net, Time.Wait]> Int NetError! = "jet_net_unix_write_bytes"`
- The receiver is by value, as `tcp_write_bytes` takes `TCPStream`. That lets the whole stream and the half share **one** leaf. No `_deadline` twin is needed, because the `#Deadline` in force is applied inside the route (`net_tcp_deadline`), and D-NET-IO-WRITER1 retires per-call deadline surfaces.
- `Compiler/JetRuntime/Source/NetUnix.jet` refactors `net_unix_write_all` into `net_unix_write_result(stream, data_value, length, all: Bool, output, error)`, mirroring `net_tcp_write_result` (`NetHandleRoutes.jet:454-482`):
  - With `all = false` it calls `net_unix_write_slice` once, publishes `jet_int_owned_from_i64(count)` to `output`, and returns 1.
  - The new `#Export(c) jet_net_unix_write_bytes(stream, data_value, length, output, error)` calls it with `all = false`.
  - `jet_net_unix_write_all_bytes[_deadline]` and `jet_net_unix_write` call it with `all = true`.
  - So there is one implementation per transport (D-NET-IO-WRITER1).
- Regenerated, never hand-edited:
  - `Compiler/JetFoundation/Source/Registry/RuntimeCExports.jet`: a bare `jet Tools/Agent/RuntimeGenerators.jet` writes it, and `--check` verifies it. `--write` is not an accepted argument; any argument outside the `USAGE` line returns an error (`RuntimeGenerators.jet:76-89`).
  - `Compiler/JetFoundation/Source/Registry/RuntimeInterface.jet`: regenerated by the runtime pack build (`Compiler/Toolchain/RuntimePack.jet`), so it arrives with the orchestrator's batch build.
- **Do not touch** the three frozen `core_closure` snapshots under `Tests/Cases/ProjectCheck/` (frozen dogfood witnesses).
  - They already list a historical `jet_net_unix_write_bytes` and `jet_net_unix_write_slice` from an older runtime (`git log -S jet_net_unix_write_bytes` finds the name only in older history: `c6dcf673a21`, `c4e65961f94`, `7dc8f11dcd4`, `20be9d938a5`).
  - If the batch suite reports them, that is a separate disposition, not part of this change.

### 3.3 Edge cases the proof must show

| # | Edge | Expected | Source of truth |
|---|---|---|---|
| E1 | A short count while the peer reads nothing (32 MiB payload, above the AF_UNIX send buffer) | `0 < first < len`; a loop over the counts delivers every byte intact | mirrors `Tests/Cases/Net/tcp_write_short_count_reaches_the_caller.case` |
| E2 | A count dropped as a statement after `!`, and after `!!` | E0419 `Jet.MustUseIgnored: \`UnixStream.write_some\` still owes a use…` at both lines; the same for `UnixWriteHalf.write_some` | `Compiler/Prelude/Diagnostics.jet:5449-5462`; the TCP case's `dropped.jet` |
| E3 | `write_some([U8]{})` on an open stream | `Ok(0)` (the TCP path's behaviour with `all = false`) | `NetHandleRoutes.jet:454-471` |
| E4 | `write_some` after `shutdown(.Write)` or `close_write()`, including empty bytes | `IOError.Closed` | the lifecycle law, `stream_lifecycle_is_one_law_on_tcp_unix_and_tls.case:2-4`; `net_unix_write_slice` checks the direction first |
| E5 | `write_some` after the peer closes | an `IOError` (EPIPE mapped through `__io_error`), and the process keeps running (no SIGPIPE) | F4 |
| E6 | The `#Deadline` expires with the buffer full | `IOError.TimedOut`; the stream stays usable | `net_tcp_wait` deadline path |
| E7 | Cancel the task while it waits | `IOError.Canceled` | same |
| E8 | The split write half writes while the read half reads in another task | progresses; the counts add up | D-NET-DUPLEX1 |
| E9 | Tiers | stdout on O1 and O2 `== o0`, stderr empty. Web is not an applicable tier: the browser target refuses the `core.net` import with E3304 ("`core.net` is not available for target `web`"), and `wasm32-wasip2` refuses every `core.net.unix_*` operation with E3305. The case states `requires: os:unix`. | I9; `Compiler/JetSema/Source/Sema/TargetSurfaces.jet:57`, `:78`, `:120-121`, `:138` |

### 3.4 Proof (run by the orchestrator on the batch compiler)

- `Tests/Cases/Net/unix_write_short_count_reaches_the_caller.case`, with the fixture `UnixWriteShortCountReachesTheCaller.fixture/{main.jet,dropped.jet}` and its `.out`. It is a copy of the TCP case's structure, `requires: os:unix`, with `fmt --check`, a `check` step for E2, and `o0`/`o1`/`o2` steps covering E1 and E3-E8.
- `Examples/Network/ShortWrites.jet` with its `.out` golden (I5): one TCP and one Unix stream, each looping over `write_some` counts until every byte is written, printing only deterministic totals. It runs on O0, O1 and O2; web is not applicable (E9).
- Then: `jet test Compiler --profile cases --filter Net/unix_write_short_count_reaches_the_caller`, `--filter Net/` (no regression in the lifecycle and read-into cases), `jet test Compiler --profile golden --filter Network/ShortWrites`, repo-wide `jet check --keep-going`, and `jet test Tests/Guards`, each recorded with the batch compiler's identity. `Compiler/package.jet` has no `guards` test profile.

## 4. Cutover lists (binding)

### 4.1 c33 (W1)

`Core/Net/Net.jet` (UnixStream, UnixWriteHalf), `Compiler/JetRuntime/Source/NetUnix.jet`, `Compiler/JetRuntime/Source/Public/Net.jet`, regenerated `RuntimeCExports.jet` and `RuntimeInterface.jet`, the new case, fixture and `.out`, and the new example `Examples/Network/ShortWrites.jet` with its `.out`. There are no callers to migrate, because this is a new API.

### 4.2 OS one-name and one-owner (W4 and W5, then W6)

- **W4, process ownership:** apply the §2.3 rows for cwd (including `path.cwd`), pid, args and exit, plus the P2 `ProcessStdin` change if attached.
- **W5, files/net/url/tasks aliases:** apply the §2.1 Files, Path, Net, URL and Tasks lists, and settle the HTTP-client `Session`. W5 starts its `Files.jet` and `Path.jet` edits only after W4's commit lands.
- **W6, env family:** after B1 and B2, and after W4 lands.
- **One writer per file at a time.** `Core/Files/Files.jet` and `Core/Files/Path.jet` pass from W4 to W5; `Core/Process/Process.jet` and `Core/Sys/Sys.jet` pass from W4 to W6. No two workers hold the same file in one wave.
- Each deleted name migrates every caller in the same commit: Core, Compiler, Jetpack, Tools, Tests, Examples and Docs (greenfield). Peer spellings gain a §2.2 row in the same commit.
- Regenerate `Compiler/Prelude/Core.rows` (`jet Tools/Agent/CoreRows.jet --write`) and the generated core-library sections after each commit.

### 4.3 Module renames (W7, c3)

Order of work, one commit each, in a quiet window with no other writer:

1. **Precursor (no behavior change).** Replace the compiler-coded module-identity literals (F18) with reads of one registry constant per module. The candidate home is `Compiler/JetFoundation/Source/Registry/CoreModules.jet`, since `Core.rows` already says module identity comes from `CoreUnits.rows`.
2. **Seed probe.** In scratch, build the compiler with the admitted seed from a trial rename tree. The seed has the old strings compiled in (F18).
   - If the build fails, admit a new seed from the precursor before step 3.
   - This is the bootstrap hazard the ballot's import-line count (1,113 lines) did not cover. The measured scale is 3,946 `core.files` references alone (§2.3 command).
3. **Renames, smallest first.** References come from `git grep -o -h -P '\bcore\.<module>\b' -- ':!Tools/Tower/.tower' | wc -l`: tui→term.ui (8), jobs→job (97), sync→replica (125), units→unit (263), collections→collection (293), tasks→task (431, after the F17 deletion), testing→test (590), files→file (3,946).
4. **args→cli is a merge (F16).** Move `Core/Args/Args.jet` into `core.cli` and `Core/Args/Layers.jet` into `core.cli.layers`, then resolve export clashes against `core.cli`: `decode`, `usage` and `has` are already exported by other modules (§2.3 census).
5. Each rename moves the directory with `git mv` in PascalCase (`Core/Files → Core/File`, and so on), regenerates `CoreUnits.rows`/`Core.rows` and runs `jet test Compiler --profile golden` on O0, O1 and O2. The final proof is the criterion's `git ls-files Core | cut -d/ -f2 | sort -u`.
6. Migration tooling stays in scratch and never becomes compiler code (AGENTS.md *Greenfield*).

**Not in the ratified list:** `Events`, `Effects`, `States`, `Builtins` and `Watcher` stay as they are. Raise them on a new ballot if singular names should be total, but not under this card.

## 5. Collection and prelude criteria (design notes; next review round)

These criteria are outside the OS/net/process scope, but they are open on this card:

- **c13, c15, c16, c17: one authored operation row set.**
  - Replace the four method tables in `Compiler/JetFoundation/Source/Collections.jet` with one row type carrying every field c13 lists.
  - JetSema, JetCodegen, docs, completion and explain all read it.
  - Delete `sema_collection_method_{contract,argument_type,result_type,operation}`, which have about 43 hits across six files at base.
  - This is a compiler-architecture change and deserves its own design review before it is built. The row schema is the single source of truth, and `Compiler/JetFoundation/Tests/DisjointCollections.jet` must move with it.
- **c7: one verb per collection job.** Run the same alias gate (W2) over the collection methods.
- **c18, c19: Set.** Each public function of `Core/Collections/Set.jet` needs a `#Test`, enforced by a guard that compares `#Test` subjects with exports. The ledger needs the D-SET-DECLINE1 rows.
- **c9, c11: prelude and core.lang.**
  - Move the prelude to a Core module, the ratified "core/prelude.jet". Declare the ambient basics there instead of listing them in a comment, and delete `Intrinsics.rows` `bare_names core.files`.
  - `core.lang` is spelled `core.compiler.lang` today (F21). D-LANGNS-NAME1=A chose `core.lang`. Tower lists it archived (`retiredAt 2026-10-29T11:05:53.303Z`), but that stamp is the bulk archive of ratified decisions: D-CORE-MODULE-MAP1 carries `retiredAt 2026-10-29T11:05:53.414Z` from the same batch, and this review treats that one as binding. An archived ratified decision still binds, so c11's `core.lang` stands and the rename is in scope.
- **c12: text.combinators.** There is no module row. Add canonical export generation and goldens.

## 6. Proposed criteria and corrections for the orchestrator (workers do not write Tower)

| P | Proposal |
|---|---|
| P1 | Attach: `#MustUse UnixWriteHalf.write_some(...) -> Int IOError!` matches `TCPWriteHalf` and `TLSWriteHalf` (same proof case). |
| P2 | Attach: `ProcessStdin.write_some` is `#MustUse` and takes `^self`, like every other partial writer (F5). Proof: an E0419 `check` step in `Tests/Cases/ProcessSessions/`. |
| P3 | Attach: each socket transport keeps one route per operation. On Unix, delete the `unix_write` and `unix_set_timeout` imports, which have no Core caller, and collapse the `*_deadline(C_NO_CALL_DEADLINE_NS)` twins (F3, D-NET-IO-WRITER1). TCP keeps the same twin pattern (`Compiler/JetRuntime/Source/Public/Net.jet:98`, `tcp_write_bytes_deadline`), so P3 covers TCP too; the alternative is a criterion that states why TCP keeps its twin. |
| P4 | c25 names an "email" module that does not exist. The criterion author must name the intended module. |
| P5 | c31's proof greps `Compiler/Prelude/Core.jet`, which does not exist, so the grep passes vacuously. The live file is `Compiler/Prelude/Core.rows`. |
| P6 | c4's guard wording, read literally, flags 310 legitimate names. The orchestrator or owner should adopt the §2.3 definition. |
| P7 | c26's proof filter `Sys/env_raw_bytes` names no existing case. The worker creates it; the EnvOverlay pending case must also pass. |
| P8 | c1, c18, c20, c22, c25, c27 and c29 proofs depend on ledger gates that do not exist (Verdict 1). W2 adds them; each criterion stays open until its gate runs. |
| P9 | Attach a structural criterion: `core.sys`, `core.process`, `core.files` and `core.net` form an acyclic `depends_on` graph in `Core.rows` (F14). |
| P10 | c30's proof matches only the name `ascii_lower`. Extend `duplicate_helpers` to compare bodies across all five c30 families (`ascii_lower`, hex digits, UTF-8 validity, JSON escaping, checked arithmetic), so `html_ascii_lower` (`Core/Text/HTML.jet:783`) and any renamed copy in the other four families count. |
| P11 | W2's report-mode gates exit 0 while violations exist. Their output is never close evidence: c1 and c30 close only on a run that "reports no alias pair" (or no duplicate body), not on exit 0. |

## 7. Owner ballots required (alternatives, trade-offs, edge cases)

**B1 — D-ENV-RAW-BYTES1 (raw-byte environment API).** c26 cites this ballot, but it was never posted. It decides only the raw-byte read and write API inside the two ratified rulings in §2.4. D-ENV-MUTATE1=A makes `vars()` fail the whole snapshot on any non-Unicode name or value. D-EFF-ENV-SNAPSHOT1=A preserves the raw before-user snapshot and has children inherit the logical Jet table. No option below amends either ruling. An option that would must name the ruling and offer the amendment as a separate choice.

- **A. Byte twins.** `env_get_bytes`, `env_set_bytes`, `env_unset_bytes`, `env_entries_bytes` and `ProcessSpec.env_bytes`.
  - Gain: obvious; mirrors `files.read`/`read_bytes`.
  - Cost: five more names.
- **B. Unions on inputs, plus one raw reader** *(recommended)*. `set`, `unset` and `ProcessSpec.env` take `String | [U8]`; the readers are `env_bytes(name: String | [U8]) -> [U8]?` and `env_entries() -> [EnvEntry{name: [U8], value: [U8]}]`.
  - Gain: two new names; follows the existing `Path | String` precedent.
  - Cost: a union parameter on a hot API.
- **C. Decline.** Non-UTF-8 stays `EnvError.NonUnicode`, the pending case becomes a ledger decline, and c26 is removed by the owner.
- Edge cases every option must answer:
  1. **Windows:** the env is UTF-16. Either the byte forms carry WTF-8 and round-trip, or they return `Unsupported` (Python's `supports_bytes_environ`).
  2. **Task context:** `#Context(env:)` is `[String:String]`, and the documented law says `set` changes only the task's context frame. A raw value needs either a bytes-keyed frame with the `String` view skipping non-UTF-8 entries (as `environment()` already does), or the option is unsound.
  3. **Validation:** NUL or `=` in a name, or an empty name, → `InvalidName`; NUL in a value → `InvalidValue`.
  4. **Whole snapshot (law, not an option):** `vars()` keeps failing the whole snapshot on any non-Unicode name or value (D-ENV-MUTATE1=A); the pending case asserts this. The raw entry list is the only byte-level enumeration.
  5. **Children:** child processes inherit the logical Jet table (D-EFF-ENV-SNAPSHOT1=A), so a raw value set through the new API reaches the child byte-exact; the pending case asserts this.
  6. **Fakes and replays:** the `Env` provider trait gains the bytes method.
  7. **Effects:** the rows stay `Env.Read` / `Env.Replace`.

**B2 — the process-owned names beyond the ratified `cwd()` and `pid()`.** D-CORE-MODULE-MAP1=A moves the jobs, but its code spells only `process.cwd()` and `process.pid()`.

- **A. Flat `env_` prefix in `core.process`** *(recommended)*: `env_get`, `env_set`, `env_unset`, `env_names`, `environment`; and `set_cwd`, `parent_pid`, `args`, `exit`.
  - Gain: extends the names already in `core.process` (`env_get`, `env_nonempty`, `env_get_or`, with 365 callers between them).
  - Cost: `env_set` must first lose its 0-caller builder meaning.
- **B. Nested `core.process.env` module** with `get`, `set`, `unset`, `names` and `all`.
  - Gain: the 54 files that already alias `env: core.sys` change only the path.
  - Cost: a new module, and `env.get` reads like a map method.
- **C. Keep the sys spellings under process** (`process.get`, `process.set`).
  - Cost: ambiguous at the call site. Not recommended.
- Also decide:
  - the POSIX identity spellings `getppid`, `getuid`, `geteuid`, `getgid`, `getegid` and `getpgrp`: Jet names or ledger declines;
  - which argument spelling with the program survives (`args.raw_argv` or the `process.argv` intrinsic).

**B3 — the `task` module alias (F17); optional.** Deleting `core.tasks.timeout`, a sleep alias (F17), removes the only member that collided with the language's `task.timeout(d)`. The parser already treats `task` followed by any other `.member` as an ordinary name (`Expressions.jet:2225-2245`), so D-CORE-MODULE-MAP1=A's ratified line `use core.task as task // tasks and locks` works unchanged. The residual risk is a future `core.task` export named `timeout`, which an alias `task` could never reach.

- **A. Keep the ratified alias; `core.task` never exports `timeout`** *(recommended; needs no ballot)*. W2's gate rejects a `core.task` export named `timeout`. No compiler change and no amendment.
- **B. Forbid a module alias named `task`.** Users write `use tasks: core.task`.
  - Cost: contradicts the ratified line above, so the ballot must quote that line and offer the amended example. It also adds a special case between language and library (I8).
- **C. Name the module differently** (for example `core.concurrency`).
  - Cost: amends a ratified map row.
- Under A, W7 does not wait on B3. B3 is posted only if the owner wants B or C, and then it must be ratified before W7 reaches `tasks`.

## 8. Worker briefs

Common rules for every brief:
- Read-only on Tower; no extra branches, stashes or refs; no `git add -A`, `git commit -a` or `git stash`.
- **Zero per-worker compiler builds** (AGENTS.md *Delegation*). A worker runs only `jet fmt --check <file>` and `jet check <file>` on files it owns, plus the generators named below. The orchestrator runs the single batch build and every suite proof.
- Paths are exclusive within a wave. A worker that finds a needed edit outside its paths reports it and does not make it.
- Commit bodies state what changed, why, and the proof commands the orchestrator will run.

### Wave 1 (three workers at once, disjoint)

**W1 — `net-unix-write-some` (c33; P1 if attached)**
- Owns:
  - `Core/Net/Net.jet`
  - `Compiler/JetRuntime/Source/NetUnix.jet`
  - `Compiler/JetRuntime/Source/Public/Net.jet`
  - `Compiler/JetFoundation/Source/Registry/RuntimeCExports.jet` (generated)
  - the new `Tests/Cases/Net/unix_write_short_count_reaches_the_caller.case`, its `.out` and `UnixWriteShortCountReachesTheCaller.fixture/`
  - the new `Examples/Network/ShortWrites.jet` and its `.out` (I5)
- Steps:
  1. Refactor `net_unix_write_all` into `net_unix_write_result(..., all, output, ...)`. Add the `jet_net_unix_write_bytes` export. Re-point `jet_net_unix_write_all_bytes[_deadline]` and `jet_net_unix_write` at the shared loop (§3.2).
  2. Add the `unix_write_bytes` import (by-value `UnixStream`) to `Public/Net.jet`.
  3. Add `#MustUse write_some` to `UnixStream` and `UnixWriteHalf`, with doc examples (§3.1).
  4. Run `jet Tools/Agent/RuntimeGenerators.jet` (a bare run writes the generated files; `--check` verifies them). Do **not** hand-edit `RuntimeInterface.jet`; the batch build regenerates it.
  5. Write the case covering E1-E9 (§3.3), modelled on `Tests/Cases/Net/TCPWriteShortCountReachesTheCaller.fixture/`.
  6. Write `Examples/Network/ShortWrites.jet` and its `.out` (§3.4).
  7. Re-anchor every locator by symbol (*Locators may shift*). Check whether socket writes go through the `core.effects` provider seam by the time W1 starts; if they do, route the new Unix write through that seam instead of a new `rt.unix_write_bytes` import, and say so in the commit body.
  8. Run `jet fmt --check` on `Net.jet`, `NetUnix.jet`, `Public/Net.jet`, the fixture's `main.jet` and the example.
- Do **not**: touch the frozen `core_closure` snapshots, delete the P3 dead leaves unless P3 is attached, or edit `Core/Process`.
- Orchestrator proof: §3.4.

**W2 — `core-surface-gates` (proof infrastructure for c1, c4, c18, c20, c22, c25, c27, c29 and c30)**
- Owns: `Tools/Agent/CoreSurfaceLedger.jet`, `Tools/Agent/CoreSourceRows.jet`, the new `Tests/Guards/core_module_owners.jet`, `Tests/Guards/duplicate_helpers.jet`.
- Steps:
  1. Add four ledger validators to `validate_ledger`:
     - (a) **alias pairs**, by the §2.1 rule, following chains, methods included;
     - (b) **bodiless rows** for the c25 and c27 module sets;
     - (c) **unowned foundation members** (c20);
     - (d) **Jet-owned foundation rows** (c22).
  2. Write `core_module_owners` with the §2.3 definition (forwarding across modules, plus the ratified job table).
  3. Make `duplicate_helpers` compare bodies, not names, across all five c30 families (P10).
  4. Land the gates in **report mode** first. The tool prints the census and exits 0 with a "pending" banner, so the gate can land in the same batch as the fixes it enforces (AGENTS.md *Collect-all*). Switch to failing mode in the batch where W4 and W5 land. Report-mode output is never close evidence for any criterion (P11).
  5. Hand the census output to the orchestrator. It becomes W4's and W5's exact deletion lists.
  6. Add a generated kept-name section to `Docs/Spec/Reference/core-library.md` through `CoreSourceRows.jet`, fed from the alias census (§2.1 rule 4).
  7. Make the alias gate reject any `core.task` (or, before the rename, `core.tasks`) export named `timeout` (B3 A).
- Do **not**: write `.jet/reports/core-surface-ledger.json` by hand, or change the comparison policy.

**W3 — `foreign-spelling-rows` (c2; the teaching half of c1)**
- Owns:
  - the `FOREIGN_*` rows in `Compiler/JetFoundation/Data/Syntax/EffectsSurface.jet`, `MathLayout.jet` and `CoreSurface.jet`
  - the sema sites that emit the unknown-name and unknown-method E0311s: `Compiler/JetSema/Source/Sema/Calls/Resolution.jet`, `Compiler/JetSema/Source/Sema/Calls/Methods.jet` and `Compiler/JetSema/Source/Sema/Expressions/MethodRoutes.jet`, plus the unknown-module-member site once located; confirm the exact sites before editing
  - E0311's UI snapshot
  - `Compiler/JetFoundation/Tests/Registry/RegistryCoverage.jet`
- Steps:
  1. Give the teaching rows a Jet target and a scope, keeping one row set (§2.2). Do not add a second table.
  2. Make sema read the rows and attach one `fix_edits` edit, with no resolution.
  3. Invert `#Test("no_row_teaches_a_foreign_spelling")` as §2.2 states, and add the test that every row's `(peer, spelling)` appears in a recorded peer surface.
  4. Seed the 20 ScriptBench Python spellings c2 names, including the method rows `sorted` and `to_list`.
  5. Update the UI snapshots for the changed fix text (I4).
- Do **not**: delete any Core alias. W4 and W5 do that and add their rows here, serialized after W3 lands.

### Wave 2 (after wave 1 lands; one migration lane)

Caller migrations rewrite files across the whole repo, so **only one worker at a time holds the migration lane**. The others author Core-side changes in their own files and migrate callers when they get the lane.

**W4 — `process-owns-jobs` (c4 for cwd, pid, args and exit; c1 Sys/Process aliases)**
- Owns: `Core/Process/Process.jet` (including P2's `ProcessStdin` change, folded in from W8), `Core/Sys/Sys.jet`, the `files.cwd` deletion in `Core/Files/Files.jet`, the `path.cwd` deletion in `Core/Files/Path.jet`, `Tests/Cases/ProcessSessions/` (P2), and the caller set from `git grep -l` at lane start. W5 touches neither cwd function and starts its own `Files.jet` and `Path.jet` edits only after W4 lands.
- Steps:
  1. Delete the 0-caller builder twins.
  2. Add `process.cwd()` (body from `sys.current_dir`) and `process.pid()`.
  3. Delete `sys.pid`, `sys.getpid`, `process.current_pid`, `sys.stop`, `sys.exitcode`, `sys.success`, `sys.current_dir`, `files.cwd` and `path.cwd`.
  4. Move `sys.hostname`'s body off `net.gethostname`.
  5. Migrate the callers with alias-aware tooling in scratch.
  6. Add teaching rows for the peer spellings (`getpid`).
  7. Regenerate `Core.rows`.
  8. If P2 is attached, make `ProcessStdin.write_some` `#MustUse` with a `^self` receiver, and add the E0419 `check` step under `Tests/Cases/ProcessSessions/`.
  9. The env family waits for B1 and B2; the setter name waits for B2.
- Orchestrator proof:
  - `jet test Tests/Guards --filter core_module_owners`, which reports only the env rows still pending B2;
  - the ledger alias gate, which reports no Sys/Process pairs;
  - goldens on O0, O1 and O2 for every touched example.

**W5 — `files-net-url-aliases` (c1 for Files, Path, Net, URL and Tasks; the c4 `Session` row)**
- Owns: `Core/Files/{Files,Path}.jet` (except `files.cwd` and `path.cwd`, and only after W4 lands), `Core/Net/{Net,IP,URL}.jet` (after W1 lands), `Core/Tasks/Tasks.jet` (the `timeout` deletion only), `Core/HTTP/Client.jet` (the `Session` decision only), `Tests/Conformance/Corpus/Core/Tasks/timeout.jet`, and the caller set when it holds the lane.
- Steps:
  1. Apply the §2.1 lists, as confirmed by W2's census.
  2. Delete `tasks.timeout` and its conformance corpus entry. Its 3 test callers witness its `Time.Wait` row, which `time.sleep` already carries: migrate them to `time.sleep`, or drop them where a `time.sleep` witness already exists.
  3. Settle the HTTP-client `Session` (§2.3).
  4. Add teaching rows for the peer spellings, delete `FileWriter.write_all`, migrate callers and regenerate.

**W8 — folded into W4.** P2's `ProcessStdin` change lives in `Core/Process/Process.jet`, which W4 owns, so W4 does it (step 8). No second worker edits that file in wave 2.

### Wave 3 (owner-gated)

**W6 — `env-family` (c4 env rows; c26)**
- Starts after B1 and B2 are ratified and W4 has landed. In wave 3 it is the only writer of `Core/Process/Process.jet` and `Core/Sys/Sys.jet`.
- Owns: `Core/Process/Process.jet`, `Core/Sys/Sys.jet`, `Core/Effects/Providers.jet`, `Compiler/JetRuntime/Source/Public/Sys.jet`, the Sys runtime route source (locate the `jet_std_env_try_set` export), the new `Tests/Cases/Sys/env_raw_bytes.case`, and the EnvOverlay pending case.
- Proof: `jet test Compiler --profile cases --filter Sys/env_raw_bytes`, plus `--filter EnvOverlay/raw_non_unicode_value_survives_child_snapshot_and_vars_fails_whole_snapshot` passing. Then the orchestrator removes the `known-failing.tsv:267` row and notifies #6933.

**W7 — `module-renames` (c3)**
- Starts after W1-W6 land, including W5's `tasks.timeout` deletion. B3 blocks it only if the owner chooses B3-B or B3-C. It runs alone, in the quiet window of §4.3.
- Owns: the whole repository, one rename per commit.

### Batch verification owned by the orchestrator (no worker)

- c5: `--filter core_spelling`.
- c8: `--filter Basics/`.
- c10: `--filter Basics/PreludeFiles` on O0, O1 and O2.
- c21: `--profile core` for each foundation module.
- c23: `--filter Units/from`.
- c24: `jet fmt --check Core` and `jet check Core`.
- c28: the specialized `--profile core` filters.
- c31: `Runtime/OneCallPerCoreModule`, after the P5 path correction.
- c32: `--filter core_constant_names`.

Each run records the batch compiler identity and is compared with the last full-suite baseline. A criterion is marked met only by its own proof on that compiler.

## 9. Risks

| Risk | Mitigation |
|---|---|
| The migration tooling regex-matches `sys.` and misses `os:`, `env:` or `cli_sys:` aliases (§2.3) | Resolve aliases per file from each `use` block; the guard re-scans after migration |
| A rename breaks the seed bootstrap (F18) | The §4.3 precursor, then the seed probe, then the renames |
| The gates land failing, and every worker is blocked | Report mode first (W2 step 4); switch to failing in the same batch as the fixes |
| Unix `write_some` semantics diverge from TCP | One shared loop shape (§3.2), and E3/E4 asserted on both transports by the lifecycle case |
| `query → encode_query` and similar deliberate names are deleted by a mechanical rule | The gate reports; the worker records the kept name in core-library.md; nothing is deleted without a census entry |
| The c4 guard is read literally (310 false hits) | The P6 definition, adopted before the guard is wired to fail |
