# Audit Rerun Catalog

This catalog extracts the original intent, core question, skill/trigger, scope, and a copy-paste rerun prompt for every historical audit and adversarial design review under `Docs/Audits/`. Its purpose is to preserve the *reusable audit ideas and lenses* in one place so any check can be rerun fresh against current `dev` even if old dated reports are later retired.

Status labels reflect each audit's state against current `dev` and Tower:
- **Active/Live**: referenced by live code, guards, specs, or fixtures.
- **Open Card**: referenced by at least one open Tower card.
- **OBE (Owner-Approval Candidate)**: 0 live references and 0 open Tower card references (158 files total across 43 top-level `.md` files and 115 probe/raw files).

## Coverage Summary

Covers **100% of all 234 files** currently tracked under `Docs/Audits/` (110 top-level `.md` reports, 3 top-level benchmark/corpus data files, and 121 files across 4 subdirectories: `Raw/` [95], `PlaceDefault20261121/` [17], `BestInExistence20261119/` [8], `DomainMatrix20260902/` [1]):

| # | Group | Top-Level `.md` | Companion / Subdir Files | Total Files | OBE Files Included |
| -: | --- | ---: | ---: | ---: | ---: |
| 1 | Language Surface, Syntax & Ergonomics | 21 | 1 (`DomainMatrix20260902/`) | 22 | 10 |
| 2 | Type System, Traits, Markers & Module Rules | 12 | 0 | 12 | 6 |
| 3 | Ownership, Memory Model, Placement & Stores | 13 | 17 (`PlaceDefault20261121/`) | 30 | 26 |
| 4 | Effects, Errors, Contexts & Concurrency | 14 | 0 | 14 | 8 |
| 5 | Compiler Architecture, SSOT & Compilation Speed | 17 | 0 | 17 | 4 |
| 6 | Backend, Codegen, Debugger & Profiler | 11 | 8 (`BestInExistence20261119/`) | 19 | 10 |
| 7 | Security, Diagnostics Safety & Hardening | 5 | 0 | 5 | 0 |
| 8 | Tooling, Packaging, Web/App Framework & DX | 11 | 0 | 11 | 3 |
| 9 | Agent Dogfooding, Conformance & Ballots | 6 | 98 (`Raw/` + 3 data files) | 104 | 91 |
| | **Total** | **110** | **124** | **234** | **158** |

---

## 1. Language Surface, Syntax & Ergonomics

### 1.1 Elegance, Complexity Ladder, Jai Parity & Multi-Language Surface Mining
- **Covered files (5):** `elegance-audit-2026-09-30.md` *(Active/Live)*, `ladder-audit-2026-10-28.md` *(Active/Live)*, `jai-parity-2026-10-16.md` *(Active/Live)*, `video-mine-five-languages-2026-08-28.md` *(Active/Live)*, `DomainMatrix20260902/Families/engineering.md` *(Active/Live)*.
- **Original Intent / Core Question:** Measure whether Jet stays simple for beginners while scaling cleanly up the complexity ladder to systems/game/engineering workloads, and harvest high-leverage ideas from peer languages (Rust, Zig, Go, Python, ES, Jai) without importing ceremony or duplicate mechanisms.
- **Trigger / Skill & Scope:** `elegance-audit` + `surface-audit` across `Docs/Spec/`, `Core/`, `Examples/`, and `Compiler/Prelude/`.
- **Copy-Paste Rerun Prompt:**
  > Run an `elegance-audit` and complexity-ladder audit on current `dev` (`Docs/Spec/`, `Core/`, `Examples/`): identify every place where a beginner pays expert ceremony, where two mechanisms solve the same problem, or where systems/game/engineering ergonomics lag peer languages, and rank concrete collapses with proof against live code.

### 1.2 "The Language Is A Library", Unified `DSL` Trait & Grammar Literals
- **Covered files (5):** `2026-10-29-language-is-a-library-census.md` *(Active/Live)*, `2026-11-26-clause-sublanguages-and-emit-review.md` *(OBE)*, `2026-11-27-unified-dsl-trait-review.md` *(OBE)*, `2026-11-27-dsl-library-ffi-extraction-review.md` *(Open Card: #7066)*, `2026-11-25-grammar-literals-review.md` *(Open Card: #7036)*.
- **Original Intent / Core Question:** Audit how much of Jet's syntax and built-in semantics (`HTML`, `SQL`, `Regex`, `Grammar`, `migration`, `protocol`, `ffi`, clause sublanguages, `Emit<T>`) is still compiler-hardcoded versus expressible as ordinary `Core`/library code through one unified `DSL` trait and smart lexer.
- **Trigger / Skill & Scope:** `first-principles-audit` + adversarial design review across `Compiler/JetParser/`, `Compiler/JetSema/`, `Compiler/Prelude/`, and `Core/`.
- **Copy-Paste Rerun Prompt:**
  > Run a "language is a library" census on `Compiler/` and `Core/`: list every compiler-hardcoded DSL, literal form, or clause sublanguage, verify whether it can be expressed through the unified `DSL` / `Grammar` library mechanism, and flag any parser/sema special cases that remain.

### 1.3 Binding, Body, Composition Laws, Call-Site Marks & Interpolation
- **Covered files (6):** `2026-11-25-binding-and-body-syntax-review.md` *(OBE)*, `2026-11-28-composition-laws-review.md` *(OBE)*, `2026-11-25-call-marks-review.md` *(Open Card: #7037)*, `2026-11-26-crossed-argument-names-review.md` *(Open Card)*, `2026-11-27-marks-conversions-type-unification-review.md` *(Open Card: #7062)*, `2026-11-26-interpolation-indentation-review.md` *(OBE)*.
- **Original Intent / Core Question:** Stress-test every syntactic rule around bindings (`^`), braced bodies, group exits, call-site mutation marks, argument naming/crossing, conversions, and indentation-preserving string interpolation for grammar ambiguities, edge cases, and formatter round-trip fidelity.
- **Trigger / Skill & Scope:** `surface-audit` + adversarial parser/sema review across `Compiler/JetParser/`, `Compiler/JetFmt/`, `Compiler/JetSema/`, and `Tests/UI/`.
- **Copy-Paste Rerun Prompt:**
  > Run an adversarial syntax and composition-law audit on bindings, braced bodies, call-site `^` marks, named arguments, conversions, and multiline string interpolation in `Compiler/JetParser/`, `Compiler/JetSema/`, and `Compiler/JetFmt/`: hunt for ambiguities, inconsistent rules across expression/statement/block sites, and formatter drift.

### 1.4 Enum Shared Fields, Typed Key Paths, `#EveryField` & Map Writes
- **Covered files (6):** `2026-11-08-D-MAP-WRITE1-review.md` *(Active/Live)*, `2026-11-26-enum-shared-fields-review.md` *(OBE)*, `2026-11-27-enum-shared-fields-review.md` *(OBE)*, `2026-11-26-typed-key-paths-review.md` *(OBE)*, `2026-11-27-typed-key-paths-implementation-review.md` *(OBE)*, `2026-11-26-every-field-check-review.md` *(OBE)*.
- **Original Intent / Core Question:** Verify soundness, memory layout, exhaustiveness, and ergonomics of data-access features: map write syntax, fields shared across enum variants, typed key paths, and `#EveryField(of: T, except: [...])` completeness checks.
- **Trigger / Skill & Scope:** Adversarial design/implementation review across `Compiler/JetSema/`, `Compiler/JetIR/`, `Core/Collections/`, and `Tests/Cases/`.
- **Copy-Paste Rerun Prompt:**
  > Audit data-access and exhaustiveness features on current `dev` (map indexing/writes, enum shared fields, typed key paths, and `#EveryField`): probe generic types, nested mutations, borrowing interactions, layout alignment, and diagnostic clarity with runnable negative and positive test cases.

---

## 2. Type System, Traits, Markers & Module Rules

### 2.1 Traits, Structural Impl Bounds, Modules, Layers & Rule Type Arguments
- **Covered files (4):** `2026-11-24-d-impl-structbound1-review.md` *(OBE)*, `2026-11-27-traits-markers-modules-units-review.md` *(Open Card: #7065)*, `2026-11-26-layer-rules-review.md` *(OBE)*, `2026-11-23-d-rule-typeargs1-review.md` *(Open Card: #6798, #6851)*.
- **Original Intent / Core Question:** Check coherence, orphan/visibility laws, structural `impl` bounds, module/method resolution, architectural layer rules, and compile-time rule type arguments for soundness holes or leaky abstractions.
- **Trigger / Skill & Scope:** Adversarial sema/type-system review across `Compiler/JetSema/`, `Compiler/Prelude/Rules.jet`, and `Docs/Spec/`.
- **Copy-Paste Rerun Prompt:**
  > Run an adversarial type-system and module-boundary review on `Compiler/JetSema/`: probe trait coherence, structural `impl` bounds, layer rules, unit families, and rule type arguments for soundness gaps, ambiguous dispatch, or unimplemented spec promises.

### 2.2 Marker Architecture: Sites, Roles, Predicates & Tier-1 Policy Collapses
- **Covered files (4):** `2026-11-26-marker-roles-wrap-lens-review.md` *(OBE)*, `2026-11-26-marker-sites-and-transient-review.md` *(OBE)*, `2026-11-26-predicate-check-review.md` *(OBE)*, `2026-11-27-tier1-policy-roles-ast-review.md` *(Open Card: #7061)*.
- **Original Intent / Core Question:** Ensure Jet's marker system has one clean, self-documenting declaration model (`impl Marker`), well-defined attachment sites and jump boundaries, composable roles/wrapping policies, and zero ad-hoc parallel marker registries.
- **Trigger / Skill & Scope:** `first-principles-audit` + adversarial design review across `Compiler/Prelude/Markers.jet`, `Compiler/JetFoundation/Source/Policy/`, and `Compiler/JetSema/Source/Sema/MarkerModules.jet`.
- **Copy-Paste Rerun Prompt:**
  > Audit Jet's marker protocol and policy architecture (`Compiler/Prelude/Markers.jet`, `Compiler/JetFoundation/Source/Policy/`, `Compiler/JetSema/`): verify every marker's site legality, jump classification, inheritance/tightening behavior, and check for split ownership or ad-hoc compiler special cases.

### 2.3 Core SSOT, Core Interface Boundaries & Core Check Discipline
- **Covered files (4):** `2026-11-27-core-ssot-monolith-review.md` *(OBE)*, `2026-11-16-core-interface-step-receipt.md` *(Open Card: #6501)*, `2026-11-23-d-core-check1-review.md` *(Active/Live)*, `api-composition-2026-10-30.md` *(Active/Live)*.
- **Original Intent / Core Question:** Verify that `Core/` exports have a single source of truth, canonical nominal identity, clean API composition across `Core`, `Jetpack`, and the build API, and fast, sound Core interface checking without monolithic coupling.
- **Trigger / Skill & Scope:** `spec-compliance-audit` + architectural census across `Core/`, `Compiler/JetSema/`, `Tools/Agent/CoreSurfaceLedger.jet`, and `Tools/Agent/CoreModuleCheck.jet`.
- **Copy-Paste Rerun Prompt:**
  > Audit `Core/` export boundaries and API composition across `Core/`, `Jetpack/`, and `Compiler/`: check for duplicate nominal identities, leaked compiler-private hooks, inconsistent naming/signatures across Core modules, and unnecessary rebuild coupling.

---

## 3. Ownership, Memory Model, Placement & Stores

### 3.1 Memory Model, Zero-Magic Trio, Implicit Copy Gate & Live-Link Retirement
- **Covered files (4):** `2026-10-23-memory-model-review.md` *(Active/Live)*, `2026-11-27-zero-magic-memory-trio-review.md` *(OBE)*, `2026-11-30-implicit-copy-gate-review.md` *(OBE)*, `2026-11-30-live-link-retirement-review.md` *(OBE)*.
- **Original Intent / Core Question:** Verify that Jet's memory model achieves Rust-grade memory safety with simpler user ergonomics, zero hidden refcounting or silent deep copies, and clean retirement of legacy live-link (`@T`) machinery in favor of `Shared<T>` / `Shared.Weak<T>`.
- **Trigger / Skill & Scope:** `first-principles-audit` + memory soundness review across `Compiler/JetSema/`, `Compiler/JetIR/`, `Core/Memory/`, and `Tests/Guards/copy_ratchet.jet`.
- **Copy-Paste Rerun Prompt:**
  > Run a memory-model soundness and performance audit on `Compiler/JetSema/`, `Compiler/JetIR/`, and `Core/`: verify zero implicit deep copies slip past the copy ratchet, check move/borrow/drop edges across loops, branches, and closures, and confirm no retired `@T` live-link paths remain.

### 3.2 Compiler-Chosen Placement, Scoped Borrows, Two-Phase Borrows & Block Footprint
- **Covered files (21):** `2026-11-21-d-place-default1-review.md` *(Open Card: #6980)* + `PlaceDefault20261121/` *(17 files: 16 OBE, 1 Active/Live)*, `2026-11-27-shared-scoped-borrow-review.md` *(OBE)*, `2026-11-27-two-phase-borrows-review.md` *(OBE)*, `2026-11-26-block-footprint-review.md` *(OBE)*.
- **Original Intent / Core Question:** Stress-test compiler-chosen stack/arena/heap placement, zero-refcount `Shared<T>` borrows across scoped concurrency, two-phase borrows in nested method calls, and static block stack/memory footprint bounds with adversarial lifetime and aliasing probes.
- **Trigger / Skill & Scope:** Adversarial soundness review + probe execution across `Compiler/JetSema/`, `Compiler/JetIR/`, `Compiler/JetBackend/`, and `Tests/Cases/Ownership/`.
- **Copy-Paste Rerun Prompt:**
  > Run an adversarial soundness audit on placement, scoped `Shared<T>` borrows, two-phase borrows, and block memory footprints in `Compiler/JetSema/` and `Compiler/JetIR/`: craft probe programs targeting aliasing, use-after-move, escaping borrows, nested mutable calls, and concurrency task boundaries.

### 3.3 Stores, `Slots<T>` / `ID<T>` Lineage, Capacity Width & Flat `String`
- **Covered files (5):** `2026-11-28-honest-pool-id-review.md` *(OBE)*, `2026-11-29-pool-capacity-width-review.md` *(OBE)*, `2026-11-30-pool-one-lineage-review.md` *(OBE)*, `2026-11-30-pool-reflected-layout-review.md` *(OBE)*, `2026-11-29-one-string-flat-storage-review.md` *(Open Card: #6756)*.
- **Original Intent / Core Question:** Validate generational/lineage safety, bounded capacity widths (`Slots<T, N>` / `Refused<T>`), compile-time IDs, reflected layouts of store-holding types, and flat two-ended-growth `String` storage for ABI correctness, zero ABA bugs, and allocation overhead.
- **Trigger / Skill & Scope:** Adversarial design + runtime ABI review across `Core/Collections/`, `Core/Text/String.jet`, `Compiler/JetBackend/`, and `Compiler/JetRuntime/`.
- **Copy-Paste Rerun Prompt:**
  > Audit `Slots<T>` / `ID<T>` generational stores and flat `String` storage across `Core/` and `Compiler/JetRuntime/`: test copy/lineage isolation, narrow index widths, reflected struct layouts, two-ended buffer growth, and string-view ownership provenance.

---

## 4. Effects, Errors, Contexts & Concurrency

### 4.1 Effect System, Provider Traits, Unification & Mutable Globals
- **Covered files (4):** `2026-11-26-effect-provider-traits-review.md` *(OBE)*, `2026-11-27-effects-concurrency-shared-unification-review.md` *(Open Card: #7064)*, `2026-11-27-large-scale-effect-ergonomics-review.md` *(Open Card: #7060)*, `2026-11-25-global-state-review.md` *(Open Card: #7032)*.
- **Original Intent / Core Question:** Test whether `#Effect` provider traits, inferred vs explicit effect rows, scoped concurrency/shared cells, and mutable module globals scale cleanly to large multi-module codebases without annotation fatigue or sneaky ambient-effect escapes.
- **Trigger / Skill & Scope:** Adversarial design & ergonomics audit across `Compiler/Prelude/Effects.jet`, `Compiler/JetSema/`, `Core/Sync/`, and `Examples/Concurrency/`.
- **Copy-Paste Rerun Prompt:**
  > Audit Jet's effect system, `#Effect` provider traits, scoped concurrency, and module globals across `Compiler/JetSema/` and `Core/`: test large call-graph effect ergonomics, closure/higher-order effect propagation, FFI effect boundaries, and purity guarantees against ambient mutation.

### 4.2 Failure Marks, Infallible Default `fn`, Two-Audience Errors & Unified `#Defer`
- **Covered files (4):** `2026-11-25-failure-marks-review.md` *(Open Card: #7034)*, `2026-11-27-infallible-default-fn-review.md` *(OBE)*, `2026-11-26-errors-two-audiences-review.md` *(OBE)*, `2026-11-27-unified-defer-marker-review.md` *(Open Card: #7063)*.
- **Original Intent / Core Question:** Verify that error propagation (`!` / `!!`), infallible-by-default functions, two-audience error formatting (`Describe.public()` vs `detail()`), and unified `#Defer` cleanup execute in exact reverse order on normal return, early return, error propagation, and stop paths without leaking internals.
- **Trigger / Skill & Scope:** `spec-compliance-audit` + adversarial control-flow review across `Compiler/JetSema/`, `Compiler/JetIR/`, `Core/Prelude/`, and `Tests/Cases/`.
- **Copy-Paste Rerun Prompt:**
  > Audit error handling and cleanup semantics on current `dev` (`!` / `!!`, infallible-default `fn`, `Describe` public/detail separation, and `#Defer`): verify unwinding order across loops, early returns, error propagation, and nested scopes, and check that internal error details cannot leak to public error outputs.

### 4.3 Execution Contexts, Directory/Env Keys, Breadcrumbs, Interaction & Randomness
- **Covered files (6):** `context-implicit-input-review-2026-11-12.md` *(Active/Live)*, `2026-11-26-execution-contexts-review.md` *(OBE)*, `2026-11-26-context-dir-env-review.md` *(OBE)*, `2026-11-26-frame-breadcrumb-review.md` *(OBE)*, `2026-11-26-interaction-provider-review.md` *(OBE)*, `2026-11-26-splittable-randomness-review.md` *(OBE)*.
- **Original Intent / Core Question:** Verify that `#Context` / `#ContextKey` scoping (including working directory, environment, `#Frame` breadcrumbs, `Interaction` providers, and splittable deterministic randomness) obeys one uniform inheritance rule across sync calls, spawned tasks, and error/log/trace propagation.
- **Trigger / Skill & Scope:** Adversarial design review across `Compiler/JetSema/`, `Compiler/JetRuntime/`, `Core/Context/`, and `Core/Random/`.
- **Copy-Paste Rerun Prompt:**
  > Audit `#Context`, `#ContextKey`, `#Frame`, `Interaction`, and splittable randomness across `Compiler/` and `Core/`: test nested context overrides, task-spawn inheritance, deterministic replay, breadcrumb capture on stop/error paths, and isolation from process-global cwd/env state.

---

## 5. Compiler Architecture, SSOT & Compilation Speed

### 5.1 Structural, Architecture, Single-Source-of-Truth & Compiler Algorithm Audits
- **Covered files (4):** `2026-10-22-architecture-review.md` *(Active/Live)*, `2026-11-05-single-source-census.md` *(Active/Live)*, `2026-11-30-structural-review.md` *(Open Card: #6635)*, `mine-for-jet-2026-09-10.md` *(Active/Live)*.
- **Original Intent / Core Question:** Take a full-repo structural X-ray of `Compiler/`, `Core/`, and `Tools/` to expose duplicated truth tables, oversized god-files, leaky phase boundaries, quadratic algorithms, and unnecessary coupling.
- **Trigger / Skill & Scope:** `first-principles-audit` + architectural census across `Compiler/`, `Core/`, `Tools/`, and `Tests/Guards/`.
- **Copy-Paste Rerun Prompt:**
  > Run a structural and single-source-of-truth audit of `Compiler/`, `Core/`, and `Tools/`: identify duplicated registries/tables, god-files, cross-phase boundary violations, and algorithmic bottlenecks, and propose concrete single-home consolidations with exact file/line evidence.

### 5.2 Sema Context, Diagnostics SSOT, Workspace Graph & Prebuilt Core
- **Covered files (4):** `2026-11-24-sema-check-context-review.md` *(OBE)*, `2026-11-30-diagnostics-one-source-review.md` *(OBE)*, `2026-11-30-workspace-one-graph-review.md` *(Open Card)*, `2026-11-30-prebuilt-core-review.md` *(OBE)*.
- **Original Intent / Core Question:** Verify compiler internal cleanliness: one checking-context record in Sema, one hand-written source for all diagnostics (`Compiler/Prelude/Diagnostics.jet`), one shared module graph per workspace check, and linking prebuilt `Core` during `jet build Compiler`.
- **Trigger / Skill & Scope:** Architectural design review across `Compiler/JetSema/`, `Compiler/JetDriver/`, `Compiler/Prelude/Diagnostics.jet`, and `Compiler/JetCLI/`.
- **Copy-Paste Rerun Prompt:**
  > Audit compiler-internal single-ownership invariants across `Compiler/JetSema/`, `Compiler/JetDriver/`, and `Compiler/JetCLI/`: verify Sema context plumbing, single-source diagnostic registration, workspace-wide module graph reuse, and prebuilt Core linking behavior.

### 5.3 Compile-Time Latency, Parallel Pipeline, Parallel Lex/Parse & Warm Comptime
- **Covered files (9):** `compile-cost-hello-2026-10-02.md` *(Active/Live)*, `compiler-latency-video-crosswalk-2026-08-24.md` *(Active/Live)*, `2026-11-26-card-676-native-handoff-crosswalk.md` *(OBE)*, `2026-11-23-parallel-pipeline-design.md` *(Active/Live)*, `2026-11-23-parallel-pipeline-review.md` *(Active/Live)*, `2026-11-23-parallel-lex-parse-design.md` *(Active/Live)*, `2026-11-23-parallel-lex-parse-review.md` *(Active/Live)*, `2026-11-23-comptime-child-design.md` *(Active/Live)*, `2026-11-23-comptime-child-review.md` *(Active/Live)*.
- **Original Intent / Core Question:** Measure Jet's compile-time throughput and hello-world latency against peer native compilers (C, Rust, Go, Zig, Odin), and stress-test designs for parallel streaming pipelines, intra-file parallel lex/parse, and warm compile-time child execution for determinism and speedup headroom.
- **Trigger / Skill & Scope:** Performance & concurrency audit across `Compiler/JetDriver/`, `Compiler/JetParser/`, `Compiler/JetSema/Source/Sema/Comptime/`, and `Tools/Perf/HelloCompile/`.
- **Copy-Paste Rerun Prompt:**
  > Measure Jet's compile latency and lines/sec throughput on hello-world and multi-file workloads (`Tools/Perf/`), break down time by phase (lex, parse, sema, comptime, IR, backend, link), compare against C/Rust/Go/Zig baselines, and audit parallel pipeline and comptime execution for determinism and bottlenecks.

---

## 6. Backend, Codegen, Debugger & Profiler

### 6.1 Copy-and-Patch `-O0`, Shared Generics & Stop-Edge Layout
- **Covered files (5):** `2026-11-23-copy-and-patch-o0-design.md` *(Active/Live)*, `2026-11-23-copy-and-patch-o0-review.md` *(Active/Live)*, `2026-11-23-shared-generic-design.md` *(Active/Live)*, `2026-11-23-shared-generic-review.md` *(Active/Live)*, `2026-11-30-stop-edge-sharing-lines-review.md` *(Open Card: #7071)*.
- **Original Intent / Core Question:** Audit `-O0` code generation speed and size (copy-and-patch stencils, shared generic code, `> 4 KB` functions) and verify that stop/panic edges from distinct source lines never merge debug/unwind locations inaccurately.
- **Trigger / Skill & Scope:** Backend & ABI soundness audit across `Compiler/JetBackend/`, `Compiler/JetIR/`, and `Tests/Cases/RuntimeStops/`.
- **Copy-Paste Rerun Prompt:**
  > Audit `Compiler/JetBackend/` `-O0` and `-O2` codegen: inspect code size per function, generic instantiation sharing, copy-and-patch stencil correctness, ABI compliance, and verify stop edges on distinct source lines preserve exact line/column attribution.

### 6.2 Best-in-Existence Debugger, Profiler & Native Debug Expression Evaluator
- **Covered files (14):** `2026-11-14-debugging-profiling-review.md` *(Active/Live)*, `2026-11-17-debug-latency-vs-lldb.md` *(OBE)*, `2026-11-18-best-debugger-profiler.md` *(OBE)*, `2026-11-18-debug-eval-native-review.md` *(Active/Live)*, `2026-11-18-debug-eval-native-review-4.md` *(Active/Live)*, `2026-11-19-debug-profile-best-in-existence.md` *(Open Card: #6960, #6970)* + `BestInExistence20261119/` *(8 probe/log files: OBE)*.
- **Original Intent / Core Question:** Benchmark `jet debug` and `jet perf` head-to-head against LLDB, GDB, and Linux `perf` on latency, hit overhead, value formatting, watchpoints, DAP parity, and compiler-backed native expression evaluation (refusing effectful expressions cleanly).
- **Trigger / Skill & Scope:** Adversarial debugger/profiler review + live peer benchmarks across `Compiler/JetDebug/`, `Compiler/JetCLI/Source/CLI/Debug*`, `Compiler/JetBackend/`, and `Tests/Cases/Debug/`.
- **Copy-Paste Rerun Prompt:**
  > Run a head-to-head debugger and profiler audit of `jet debug` and `jet perf` against LLDB/GDB/`perf` on the same native binary: measure attach/step/breakpoint latency, verify expression evaluation semantics and effect refusal, check local variable/slice/enum inspection, and report every gap with runnable repros.

---

## 7. Security, Diagnostics Safety & Hardening

### 7.1 Security Deep Scans, Tower Control Plane, Hardening Rig & Diagnostic Safety
- **Covered files (5):** `security-deep-scan-2026-08-03.md` *(Active/Live)*, `security-deep-scan-2026-08-03-full-tower-control-plane.md` *(Active/Live)*, `security-closure-2026-09-02.md` *(Active/Live)*, `hardening-rig.md` *(Active/Live)*, `2026-11-15-diagnostic-safety-audit.md` *(Active/Live)*.
- **Original Intent / Core Question:** Hunt for exploitable vulnerabilities across the compiler, runtime, Jetpack, dev servers, Tower control plane, and diagnostics (path traversal, command injection, symlink/hardlink escapes, secret/PII leakage in error messages, `#Unsafe` soundness, and fuzz/hardening regressions).
- **Trigger / Skill & Scope:** Security deep-scan + adversarial exploit audit across `Compiler/`, `Core/`, `Jetpack/`, `Tools/Tower/`, `Tools/WebTest/`, `Docs/Spec/safety.md`, and `Tests/Fuzz/`.
- **Copy-Paste Rerun Prompt:**
  > Run a security deep-scan and diagnostic-safety audit across `Compiler/`, `Core/`, `Jetpack/`, and `Tools/`: test for path traversal, symlink/hardlink escapes, command/argument injection, unbounded resource consumption, secret/PII leakage in diagnostics, and unaudited `#Unsafe` regions.

---

## 8. Tooling, Packaging, Web/App Framework & Developer Experience

### 8.1 Jetpack, C Toolchain Parity, Devenv Parity & Offline Closures
- **Covered files (4):** `2026-07-24-devenv-parity.md` *(Active/Live)*, `field-audit-2026-07-31.md` *(Open Card: #1344, #1346)*, `dogfood-jetpack-usage-experience-2026-08-30.md` *(Active/Live)*, `2026-11-26-hangar-1gib-closure-export-import-receipt.md` *(OBE)*.
- **Original Intent / Core Question:** Audit Jetpack's real-world usability, Nix/devenv parity, Zig-style C toolchain ergonomics, and large (`> 1 GiB`) offline closure export/import integrity.
- **Trigger / Skill & Scope:** `persona-audit` + field audit across `Jetpack/`, `Tools/JetpackInfra/`, `Tools/Packaging/`, and `Docs/Spec/Packaging/`.
- **Copy-Paste Rerun Prompt:**
  > Run a field and parity audit of `Jetpack/` and `jet cc` / C interop tooling: test end-to-end lock, fetch, offline closure export/import, Nix compatibility, and C toolchain invocation on real multi-dependency projects, reporting UX friction and spec gaps.

### 8.2 Web/App Framework Shape, Export Targets & Optimistic Sync
- **Covered files (3):** `2026-11-13-web-app-framework-shape-review.md` *(Active/Live)*, `2026-11-14-d-export-target1-review.md` *(Active/Live)*, `2026-11-16-d-optimistic1-review.md` *(Active/Live)*.
- **Original Intent / Core Question:** Stress-test Jet's web/app framework architecture, target export boundaries (native/web/Wasm), and optimistic client-server sync / conflict recovery model before building out surface APIs.
- **Trigger / Skill & Scope:** Adversarial design review across `Core/UI/`, `Core/Web/`, `Tools/WebTest/`, `Docs/Proposals/2026-11-13-web-app-framework-shape.md`, and `Docs/Proposals/2026-11-15-sync-partial-bootstrap-and-local-only.md`.
- **Copy-Paste Rerun Prompt:**
  > Audit Jet's web/app framework, export targets, and optimistic sync model against current `Core/UI/`, `Core/Web/`, and `Tools/WebTest/`: check reactive state boundaries, DOM/Wasm bundle parity, accessibility export, offline queue conflict handling, and hot-reload recovery.

### 8.3 Developer Experience, CLI Accessibility, `jet primer` & Power Asserts
- **Covered files (4):** `developer-experience.md` *(Active/Live)*, `cli-diagnostics-accessibility.md` *(Active/Live)*, `2026-11-26-jet-primer-review.md` *(OBE)*, `2026-11-26-power-asserts-review.md` *(OBE)*.
- **Original Intent / Core Question:** Evaluate end-to-end developer experience ("one program, observed once, rendered everywhere"), CLI/diagnostic screen-reader and `NO_COLOR` accessibility, `jet primer` onboarding clarity, and structural `assert_eq` power-assert diffs.
- **Trigger / Skill & Scope:** `persona-audit` + `spec-compliance-audit` across `Compiler/JetCLI/`, `Compiler/JetTestKit/`, `Compiler/Prelude/Diagnostics.jet`, and `Docs/Spec/Guides/`.
- **Copy-Paste Rerun Prompt:**
  > Run a developer-experience and CLI accessibility audit on `jet` (`Compiler/JetCLI/`, `Compiler/JetTestKit/`, `Compiler/Prelude/Diagnostics.jet`): test `NO_COLOR`, plain-text legibility, diagnostic what/why/fix actionability, `jet primer` accuracy, and power-assert failure diffs on realistic broken programs.

---

## 9. Agent Dogfooding, Conformance & Ballots

### 9.1 Fresh-Agent 5/5 Dogfood Reruns & Cold-Context Workload Benchmarks
- **Covered files (103):** `dogfood-jet-experience-5-of-5.md` *(Active/Live)*, `fresh-agent-5-of-5-rerun-2026-08-30.md` *(Active/Live)*, `fresh-agent-5-of-5-rerun-2026-08-31.md` *(Active/Live)*, `fresh-agent-5-of-5-rerun-2026-09-05.md` *(Active/Live)*, `Raw/` *(95 files under `Raw/2393R1/`: 4 Active/Live witnesses in `hostile_closeout_ledger.jet`, 91 OBE)*, `agent-workload-corpus.md` *(Active/Live)*, `agent-workload-corpus-report.tsv` *(Active/Live)*, `cold-agent-jet-baseline.json` *(Active/Live)*, `cold-agent-jet-scoreboard.json` *(Active/Live)*.
- **Original Intent / Core Question:** Measure whether a cold agent with zero prior Jet exposure can discover syntax, Core APIs, and diagnostics from `jet` tooling alone and complete matched real-world tasks at 5/5 quality, tracking verdict fidelity, latency, context economy, and repair determinism.
- **Trigger / Skill & Scope:** `persona-audit` (cold-agent / novice evaluation) using `Tools/AgentEval/RunColdContext.jet`, `Tools/AgentEval/Tasks/tasks.json`, `Tests/AgentWorkloads/`, and `Tests/Guards/hostile_closeout_ledger.jet`.
- **Copy-Paste Rerun Prompt:**
  > Run a cold-context agent dogfood evaluation against current `dev` using `Tools/AgentEval/RunColdContext.jet` and `Tests/AgentWorkloads/`: measure first-try pass rate, diagnostic actionability, context bytes, and repair turns on matched tasks, and map every friction point or misleading error to a deduplicated issue.

### 9.2 Decision & Ballot Redesign Reviews
- **Covered files (1):** `ballot-redesign-r5-review-2026-11-18.md` *(Open Card: #6048, #6548, #6780)*.
- **Original Intent / Core Question:** Adversarially review pending owner decision ballots to ensure every option is steel-manned, concrete Jet code comparisons are accurate and runnable, hidden trade-offs are exposed, and zero misleading framing or ELI5 jargon slips through.
- **Trigger / Skill & Scope:** Adversarial ballot review using `Tools/Agent/Ballots/Validate.jet` and `Tools/Agent/Ballots/ELI5-STANDARD.md` against open decisions in Tower.
- **Copy-Paste Rerun Prompt:**
  > Run an adversarial review of all open Tower decision ballots (`Tools/Agent/Ballots/Validate.jet` + `ELI5-STANDARD.md`): verify every option's code examples compile or match current `dev` semantics, check that trade-offs are steel-manned honestly, and flag any loaded framing or missing alternatives.
