# Pre-Build Adversarial Audit — Tighten-Only Policy Law, Role-Trait Law, AST-Follows-Surface, and `spec.md` Trim

- **Date:** 2026-12-11
- **Card / Scope:** `#7061` (c1 pre-build adversarial audit gating c2–c4 and c9–c12):
  1. Tighten-only policy law (narrowing vs widening paths across `JetFoundation`, `JetDriver`, `JetSema`, and `Jetpack`).
  2. Role-trait law (hardcoded Core type-name string matches in `JetSema` and `.new` compiler magic vs declared role traits and markers).
  3. AST-follows-surface internal collapse (`Item.MarkerDecl`/`EffectDecl`/`Tag`/`FactDecl`, `ASTStmtKind` loop/jump/marked unification, and `#loop` → `#run` parser desugaring).
  4. `Docs/Spec/spec.md` trim to durable contracts plus the fenced-block parser guard.
- **Checkout:** `dev` at `7b38e65d166`.
- **Verification basis:** Static code and registry inspection on `7b38e65d166`, plus read-only execution of two existing guards using the pre-built compiler (`Compiler/JetCLI/.jet/build/jet`):
  - `jet Tools/Agent/AgentDocFlags.jet --policy-only` → exit 0 (`documentation-policy: ok (79 guidance files; plans/status and retired mirrors checked)`).
  - `jet Tools/Agent/SpecBlocks.jet --check` → exit 0 (`spec-blocks: 2 file(s), 73 jet block(s) (72 file-level, 1 statement-wrapped, 0 failed), 2/2 ignored`).
  - No compiler rebuild and no test-suite run were performed; runtime behavioral claims below that require execution are explicitly marked with their required tier proofs.
- **Relation to prior review:** Supersedes `Docs/Audits/2026-11-27-tier1-policy-roles-ast-review.md` (audited on `56bf8b0811d`). Between `56bf8b0811d` and `7b38e65d166`, ten decisions on `#7061` were ratified, semantic policy switches were deleted, `Tests/Guards/kernel_types.jet` and `Tools/Agent/SpecBlocks.jet` landed, and the AST moved from a heap-boxed `Stmt` enum to flat Structure-of-Arrays (`ASTTables` + `ASTStmtKind`). This audit re-attacks all four pillars against the live tree.

---

## 0. Verdict

**Hold build start on c3 and c4 until five concrete live-tree defects and scope traps are resolved; open a policy-lattice repair before closing `#7061`.**

Even though the policy-switch deletion slice (c2) is marked met and ten decisions are ratified (`D-OVERFLOW-BLOCK1=A`, `D-NEW-RETURN1=A`, `D-DOT-STATIC1=A`, `D-DYNDATA-ROLE1=A`, `D-ROLE-FACTS1=A`, `D-NO-HIDDEN-COPY1=A`, `D-VERDICT-7061-1`, `D-VERDICT-7061-2`, `D-STRING-SLICE-NOCOW1=A`, plus `D-COPIES-LINT1=A` superseded by `D-VERDICT-7061-1`), adversarial inspection of `7b38e65d166` uncovered **real, silent holes in every one of the four areas**:

| ID | Defect / Trap | Where it bites | Severity | Disposition |
|---|---|---|---|---|
| **A1** | **`policy_gate_widens` both rejects tightening to `.Forbid` and permits widening to `.Relaxed`/`.Skip`/`.Allow`.** | `Compiler/JetFoundation/Source/Policy/Policy.jet:367-386`, duplicated verbatim in `Jetpack/PackageModel/Source/Merge/FactLaw.jet:240-254` | **Blocker (safety law broken)** | Criterion repair on `#7061` (single source of truth + exhaustive lattice `#Test`s). |
| **A2** | **Nested `#Runtime(.Only) { #Runtime(.NoEager) { … } }` never triggers E0355.** `PolicyLoad.jet:89` only chains enclosing block targets for `PolicyKey.Checks`, and `Statements.jet:2031` silently ignores inner `.NoEager` instead of rejecting widening. | `Compiler/JetDriver/Source/Driver/PolicyLoad.jet:89`, `Compiler/JetSema/Source/Sema/Statements.jet:2028-2039` | **High (widening gap)** | Criterion repair on `#7061` (generalize span-enclosure chaining to all block-scoped keys + UI snapshot). |
| **A3** | **`Tests/Guards/kernel_types.jet` guards only a 26-name blacklist while 46 unguarded Core types in `CoreHeads.jet` account for 308 references across 56 Sema files.** Meanwhile `ceilings.tsv` still carries **160 uses** across 43 files, including **33 `.new` magic sites** across 15 files. | `Tests/Guards/kernel_types.jet:52-56`, `Tests/Guards/kernel_types/ceilings.tsv` (90 rows), `Compiler/JetSema/Source/Sema/CoreHeads.jet` (55 constants) | **Blocker (c3 scope & honesty)** | Criterion / owner ballot: decide whether the guard expands to Core exports minus the 22+3 allow-list, and resolve remaining kernel vs Core `.new` sites. |
| **A4** | **AST collapse assumptions drifted after the SoA `ASTTables` migration, and two representation traps remain unaddressed:** (a) multi-leaf effects are **`Item.Enum` + `impl Effect`**, not only `struct`; (b) `#loop` lives in **three** nodes (`ASTStmtKind.ComptimeBlock`, `Item.TemplateLoop`, `DeriveBodyItem.Loop`) and `Item` has **no** `ComptimeBlock` variant; (c) `PreludeRows.jet` embeds literal `MarkerDecl{...}` AST values. | `Compiler/JetFoundation/Source/AST/{Items,Nodes,Views,Overlay,Remap,Walk}.jet`, `Compiler/JetSema/Source/Sema/PreludeRows.jet`, `Compiler/JetCodec/Source/SyntaxCodec.jet` | **Blocker (c4 design)** | Criterion refinement on `#7061 c4` before editing ~150 files. |
| **A5** | **`Docs/Spec/spec.md` is still 7,888 lines (only −662 lines since Nov 27), contains a direct self-contradiction on inline script dependencies, retains 624 E-code/internal-path lines and `S58`, and has 16 live `spec.md:<line>` source citations that are already stale.** | `Docs/Spec/spec.md:4893,7803-7808,7867-7869`, 16 source/test files citing `spec.md:<line>` | **Medium (c4 trim & hygiene)** | Criterion checklist items on `#7061 c4` (contract-only cut, contradiction fix, section-heading citation migration, expand `SpecBlocks.jet` discovery). |

**Pareto ordering** (largest structural leverage first):
1. Fix **A1 + A2** immediately — small, localized blast radius (3 files) that closes real soundness holes in the policy-tightening law.
2. Execute **Part 3 (AST-follows-surface)** after pinning A4's `Item` + `MarkedKind` + `#loop` representation — eliminates ~1,911 `Item` match sites across ~150 files and halves `ASTStmtKind` from 36 to 17 across 520 dispatch sites.
3. Drain **Part 2 (Role-trait law + `.new`)** from 160 → 0 guarded uses in `ceilings.tsv` and close the `CoreHeads.jet` allow-list gap (A3).
4. Finish **Part 4 (`spec.md` trim)**, repair the 16 stale line citations, and remove the inline-dependency contradiction (A5).

---

## 1. Strongest Existing Peer Solutions (Primary Sources)

| Area | Peer System | Mechanism & Primary Source | Takeaway for Jet |
|---|---|---|---|
| **Tighten-only policy law** | **Rust** (`rustc` lints & editions) | [The rustc Book — Lints](https://doc.rust-lang.org/rustc/lints/index.html) and [The Rust Edition Guide](https://doc.rust-lang.org/edition-guide/). Lint levels (`allow`/`warn`/`deny`/`forbid`) are strictly diagnostic and monotonic (`forbid` cannot be overridden by inner `allow`); semantic changes happen only at edition boundaries with `cargo fix`, never via scoped dialect switches that flip arithmetic or memory meaning. | Validates Jet's single `PolicyCombine.Tighten` rule, and highlights why A1 (permitting `.Default -> .Relaxed` or rejecting `.Default -> .Forbid`) violates basic lattice monotonicity (`forbid` must be top, never unreachable from looser rungs). |
| **Closed kernel vs library roles** | **Rust** (`#[lang = "..."]`) | [The Rust Unstable Book — `lang_items`](https://doc.rust-lang.org/unstable-book/language-features/lang-items.html) and [Rustc Dev Guide — Lang Items](https://rustc-dev-guide.rust-lang.org/lang-items.html). Compiler-known semantics are confined to a small, explicitly audited set of lang items (`Copy`, `Drop`, `Sized`, operator traits); ordinary standard-library types carry zero compiler name-matching magic. | Supports `D-ROLE-FACTS1=A`'s closed 22-carrier kernel + 3 literal types, and exposes why `CoreHeads.jet`'s 46 unguarded ordinary Core types (A3) break the lang-item boundary. |
| **Uniform `struct`/`enum` + role conformances** | **Swift** (attached/freestanding macros & property wrappers) | [The Swift Programming Language — Macros](https://docs.swift.org/swift-book/documentation/the-swift-programming-language/macros/). User-defined declaration/member roles are ordinary `struct` types conforming to typed role protocols rather than parallel AST declaration kinds per role. | Validates collapsing `Item.MarkerDecl`/`EffectDecl`/`Tag`/`FactDecl` into `Item.Struct`/`Item.Enum` + `impl Role`, and underscores that role metadata should be derived once from the conformance rather than duplicated in parallel companion items. |
| **Compile-time generation without parallel ASTs** | **Zig** (`comptime` & SoA `Ast.NodeList`) | [Zig Language Reference — `comptime`](https://ziglang.org/documentation/master/#comptime) and Zig's flat SoA `std.zig.Ast` (`MultiArrayList` of `Tag` + `Data` + `extra_data`). Compile-time loops use ordinary language control flow, and flat SoA AST nodes keep tag counts compact by factoring uniform heads/payloads into typed sub-tags in `extra_data`. | Directly matches Jet's SoA `ASTTables` (`Nodes.jet`), proving that collapsing `ASTStmtKind` from 36 → 17 works cleanly when `MarkedKind` and `LoopHead` live as compact sub-tags in `stmt_a`/`extra`, never by re-parsing raw `Marker` arguments. |
| **Concise normative specification** | **Go** (`go.dev/ref/spec`) | [The Go Programming Language Specification](https://go.dev/ref/spec). The normative spec states durable language semantics and compact EBNF grammar while keeping CLI flags, package mechanics, standard library inventories, and compiler diagnostics out of the language spec. | Sets the bar for trimming `Docs/Spec/spec.md` from 7,888 lines down to durable language contracts while pointing to live registries (`Compiler/JetFoundation/Data/Syntax/`, `Compiler/Prelude/`, `Docs/Spec/Reference/`). |

---

## 2. Part 1 — Tighten-Only Policy Law

### 2.1 Live Inventory (`7b38e65d166`)

The semantic switches targeted by `#7061 c2` have been removed from `Compiler/JetFoundation/Source/AST/Statements.jet:47-69` (`PolicyKey`) and `Compiler/JetFoundation/Source/Policy/Policy.jet:138-184` (`PolicyCombine`, `POLICY_RULES`):

- `PolicyCombine` has **one** variant: `Tighten` (`Policy.jet:138-140`), guarded by a compile-time `POLICY_COMBINE_COUNT` check (`Policy.jet:146`) and `#Test` (`Policy.jet:194-198`).
- `ScopedGC` (`#Policy(gc)`, `gc: true`, `Mem.Gc`), `Arithmetic` (`#Overflow(...)`), `copies: .Explicit`, `failures: .Explicit`, and `sentries: .Off` are **0 hits** in `Compiler/`, `Core/`, `Examples/`, and `Docs/Spec/spec.md` (only documented as retired in `Docs/Spec/syntax-decisions.md:375-397` and negative-tested in `Jetpack/PackageModel/Tests/PkgIntegrationPolicyScope.jet:98`).
- The 20 live `PolicyKey` values (`Policy.jet:161-184`) fall into four groups:
  1. **17 audited gates** (`Unsafe`, `Impure`, `Nondeterministic`, `DependencyGrant`, `BuildFlag`, `SessionFlag`, `TrustGrant`, `ForcePin`, `TaintScrub`, `DutyDrop`, `StateTransition`, `PrecisionDemotion`, `Structure`, `LintAllow`, `CheckRemoval`, `LinkOverride`, `HostFacts`) — `POLICY_ALL_SCOPES` (5 rungs: `Organization`, `Package`, `Module`, `Function`, `Block`).
  2. **`ExplicitUnits`** — `POLICY_PACKAGE_SCOPES` (4 rungs), single value `.Enabled` (purely adds type errors for implicit units).
  3. **`Runtime`** — `POLICY_BODY_SCOPES` (`Function`, `Block`), values `.NoEager` and `.Only` (`#Runtime(.NoEager)` / `#Runtime(.Only)`).
  4. **`Checks`** — `POLICY_PACKAGE_SCOPES` (4 rungs), values `.Allow` and `.Forbid`. Verified in `Compiler/JetDriver/Source/Driver/PolicyChecks.jet:45-163`: `.Forbid` runs O2 kept-check analysis and emits compile error `E2128` without removing checks or altering generated code — strictly tighten-only.

### 2.2 Adversarial Attacks on the Live Implementation

#### Attack 1.1 — `policy_gate_widens` rejects legal tightening to `.Forbid` (broken monotonicity)

Read `Compiler/JetFoundation/Source/Policy/Policy.jet:367-386` (and its verbatim copy `Jetpack/PackageModel/Source/Merge/FactLaw.jet:240-254`):

```jet
policy_gate_widens: fn(outer: PolicyValue, inner: PolicyValue) -> Bool {
    if outer == PolicyValue.Forbid && inner == PolicyValue.Allow { return true }
    if inner == PolicyValue.Allow { return false }
    if outer == PolicyValue.Forbid { return inner != PolicyValue.Forbid }
    if outer == PolicyValue.Obligations {
        return inner != PolicyValue.Obligations && inner != PolicyValue.Track
    }
    if outer == PolicyValue.PerSite && (inner == PolicyValue.Track || inner == PolicyValue.Skip || inner == PolicyValue.PerSite) {
        return false
    }
    if outer == PolicyValue.Default || outer == PolicyValue.GateOnly || outer == PolicyValue.Relaxed {
        if inner == {
            .Track | .Obligations | .Default | .GateOnly | .Relaxed | .Skip -> return false
            .Enabled | .Limit(_) | .Forbid | .PerSite | .Allow | .NoEager | .Only -> {}
        }
    }
    if outer == PolicyValue.Track && inner == PolicyValue.Track { return false }
    if outer == PolicyValue.Skip && inner == PolicyValue.Skip { return false }
    true
}
```

- When `outer` is `Default`, `GateOnly`, `Relaxed`, `Obligations`, `PerSite`, `Track`, or `Skip`, and an inner rung writes **`inner == PolicyValue.Forbid`**, every `return false` guard misses `.Forbid`, so execution falls through to line 385 and returns **`true` (`PolicyError.Widening`)**!
- Consequence: a package **cannot tighten** an organization's `unsafe: .Default`, `unsafe: .GateOnly`, or `unsafe: .Obligations` floor to `unsafe: .Forbid`! `FactLaw.jet:246-248` explicitly classifies `Default/GateOnly/Relaxed -> Forbid` as `SafetyRelation.Widen`!
- Why tests missed it: `Compiler/JetFoundation/Tests/PkgIntegrationPolicyScope.jet` only tests `Obligations -> Relaxed` (rejected), `Forbid + --gate allow` (rejected), and `GateOnly + --gate allow` (accepted). It never tests tightening `Default/GateOnly/Obligations -> Forbid`.

#### Attack 1.2 — `policy_gate_widens` permits genuine widening (`Default`/`GateOnly` → `Relaxed`/`Skip`, and `PerSite` → `Skip`)

- At `Policy.jet:377-380`, `Default`, `GateOnly`, and `Relaxed` are collapsed into one equivalence class, AND `.Skip` is included in their non-widening targets:
  - `outer = .Default`, `inner = .Relaxed` returns **`false`** (accepted!). Yet `Compiler/JetSema/Source/Sema/UnsafeObligations.jet:959` checks `value != PolicyValue.Relaxed` to **remove the mandatory `#Unsafe("reason")` compile error**. An inner package setting `unsafe: .Relaxed` therefore **removes compile errors** imposed by an outer `unsafe: .Default` or `unsafe: .GateOnly` rung — a direct violation of the tighten-only law.
  - `outer = .Default` or `.GateOnly`, `inner = .Skip` returns **`false`** (accepted!), even though `UnsafeObligations.jet:951-955` treats `.Skip` as only valid under `.PerSite` and falls back to `.Track` otherwise — silently masking a nonsensical transition instead of rejecting it at policy resolution.
  - `outer = .GateOnly`, `inner = .Default` returns **`false`** even though `GateOnly` forbids ungated escapes while `Default` permits them.

#### Attack 1.3 — `PolicyValue.Allow` shortcut breaks `policy_resolve` isolation

- At `Policy.jet:369` (`if inner == PolicyValue.Allow { return false }`) and `FactLaw.jet:241` (`if inner == PolicyValue.Allow { return outer == PolicyValue.Forbid }`), `.Allow` is accepted as non-widening inside **`Obligations`**, **`Track`**, **`GateOnly`**, **`PerSite`**, **`Default`**, **`Relaxed`**, and **`Skip`**.
- This exists solely because `Compiler/JetFoundation/Source/Policy/Gates.jet:54-56` fabricates a synthetic `PolicyDeclaration{value: PolicyValue.Allow, scope: PolicyScope.Block}` to test CLI `--gate name=allow` against `.Forbid`.
- Fix: separate CLI invocation-gate admission (`policy_resolve_with_gates` checking `policy_gate_forbidding`) from the `PolicyValue` tightening partial order, so `PolicyValue.Allow` is strictly wider than every stricter gate mode (`Forbid`, `Obligations`, `Track`, `GateOnly`, `PerSite`, `Default`) rather than special-cased to bypass widening checks.

#### Attack 1.4 — Nested `#Runtime(.Only) { #Runtime(.NoEager) { … } }` escapes E0355

- `Policy.jet:180` explicitly documents the law: `// #Runtime(.NoEager) inside #Runtime(.Only) would widen it.` and `Policy.jet:360` implements `if key == PolicyKey.Runtime { return outer == PolicyValue.Only && inner == PolicyValue.NoEager }`.
- **However**, `Compiler/JetDriver/Source/Driver/PolicyLoad.jet:89` only matches enclosing `target` spans for `PolicyKey.Checks`:
  ```jet
  encloses: if rule.key == PolicyKey.Checks { candidate.key == rule.key && jet_driver_policy_encloses(candidate.target, target) } else { candidate.target == (Val(target)) }
  ```
- Consequently, a nested block `#Runtime(.Only) { #Runtime(.NoEager) { … } }` has two distinct `target` spans; `PolicyLoad.jet` never passes them together to `policy_resolve(PolicyKey.Runtime, chain)`, so **no E0355 is emitted**.
- Worse, `Compiler/JetSema/Source/Sema/Statements.jet:2031` silently ignores the inner `.NoEager` (`if sema_policy_runtime_mode(declarations) == .Val(mode) && !sema_runtime_policy_only(outer_runtime)`), hiding the widening attempt instead of reporting it. (The same gap applies to a `#Runtime(.Only)` function containing a `#Runtime(.NoEager) { … }` block, because function-level `#Runtime` is read from `func.markers` at `FunctionCheck.jet:835` rather than emitted into `program.policy_declarations` for `PolicyLoad.jet` to validate!)

#### Attack 1.5 — Duplicated policy lattice (I8 violation) & stale `syntax-decisions.md`

- `Jetpack/PackageModel/Source/Merge/FactLaw.jet:221-254` duplicates both `policy_value_display` (`pkg_policy_value_display`) and `policy_gate_widens` (`pkg_policy_gate_widens`) even though `FactLaw.jet` already depends on `jet_foundation.PolicyValue`. Under AGENTS.md **I8 (One mechanism)**, `FactLaw.jet` must call `jet_foundation.policy_gate_widens` and `jet_foundation.policy_value_display` directly.
- `Docs/Spec/syntax-decisions.md:400` states *"A source `#Policy(…)` sets only `explicit_units`, which tightens."* — contradicted by `Compiler/JetParser/Source/Parser/Declarations/Policies.jet:157-161`, which also accepts `#Policy(checks: .Forbid)` and `#Policy(checks: .Allow)`.

### 2.3 Required Lattice Order & Proof Plan

Define one explicit partial order in `Policy.jet` (and remove `FactLaw.jet`'s copy):

- **Strictest (top):** `.Forbid` — **every** gate value tightens to `.Forbid`; `.Forbid` tightens only to `.Forbid`.
- **Gate strictness chain (strict → loose):** `.Forbid` > `.Obligations` > `.Track` > `.PerSite` (local opt-in to `.Track`/`.Skip`) > `.GateOnly` > `.Default` > `.Relaxed` > `.Allow` (with `.Skip` only permitted as a per-site choice inside `.PerSite`).
- **Required proofs:**
  1. Exhaustive pairwise matrix `#Test` in `Policy.jet` asserting every `(outer, inner)` pair for `Unsafe`, `GateOnly`-family gates, `Checks`, `Runtime`, and `ExplicitUnits`.
  2. UI snapshots proving `E0355` on: (a) `unsafe: .Default` → `unsafe: .Relaxed`, (b) `#Runtime(.Only) { #Runtime(.NoEager) { … } }`, and (c) `#Runtime(.Only) fn` containing `#Runtime(.NoEager) { … }`.
  3. Positive `#Test` proving `unsafe: .Default` → `.Forbid` and `unsafe: .Obligations` → `.Forbid` succeed.

---

## 3. Part 2 — Role-Trait Law, Sema Core Name Matches, and `.new` Magic

### 3.1 Live Inventory (`7b38e65d166`)

`D-ROLE-FACTS1=A` established `Tests/Guards/kernel_types.jet`, which pins:
- **22 kernel carriers** (`KERNEL_TYPES_KERNEL`, `kernel_types.jet:41-44`): `View`, `ViewMut`, `Pin`, `ViewIter`, `Ptr`, `Group`, `Task`, `Shared`, `SharedGuard`, `Weak`, `Cell`, `Atomic`, `Atom`, `Mutex`, `Sender`, `Receiver`, `Condition`, `Dyn`, `Authority`, `Iter`, `Stream`, `ComputeViewMut`.
- **3 literal/precise types** (`KERNEL_TYPES_LITERAL`, `kernel_types.jet:47`): `Duration`, `Decimal`, `Fraction`.
- **26 guarded names** (`KERNEL_TYPES_GUARDED`, `kernel_types.jet:52-56`): 25 ordinary Core type names + `"new"`.

Live census from `Tests/Guards/kernel_types/ceilings.tsv` (**90 rows across 43 Sema files = 160 remaining uses**; 5 names already drained to 0: `Pool`, `JSON`, `TOML`, `YAML`, `CSV`) and `not_types.tsv` (12 reviewed non-type rows = 16 strings):

| Cluster | Names in `ceilings.tsv` | Remaining uses | Primary Sema files |
|---|---|---|---|
| **`.new` magic** | `new` | **33** (15 files) | `Calls/Static.jet` (4), `Comptime/Fold.jet` (3), `Expressions/{Constructors,DomainOperators,LoopValues,Unary}.jet` (3 each), `BudgetSpecs.jet` (2), `CoreUsage.jet` (2), `Effects/Checks.jet` (2), `Expressions/FieldRefs.jet` (2), `Scopes.jet` (2), `SharedCycles.jet` (2), `Calls/{Core,Game}.jet` (1 each) |
| **Time & calendar types** | `Instant` (25), `DateTime` (8), `ZonedDateTime` (6), `Date` (6), `LocalTime` (5), `LocalDate` (5) | **55** | `Expressions/{DomainOperators,Binary}.jet`, `Registration/{Derives,LazyDerives,Items}.jet`, `CodecTraits.jet`, `Calls/{DataFilterSQL,Plugin,Resolution,Static}.jet`, `CoreHeads.jet`, `GateLedger.jet`, `MarkerRules.jet`, `Patterns.jet`, `PreludeRows.jet`, `Statements/ContextBlocks.jet`, `Expressions/Dyn.jet` |
| **OS / file / process handles** | `FileReader` (7), `TempDir` (5), `TempFile` (3), `ProcessChild` (3), `MappedFile` (2), `FileWriter` (2), `FileScope` (2), `FileLock` (2) | **26** | `Calls/Core.jet` (15), `Calls/Methods.jet` (3), `TypeRelations.jet` (3), `Ownership/Copy.jet` (2), `Statements/ForIn.jet` (2), `CoreHeads.jet` (1) |
| **Collections & handle IDs** | `Set` (17), `ID` (15) | **32** | `Expressions/LoopValues.jet` (9), `CoreUsage.jet` (6), `Expressions/Literals.jet` (3), `Calls/Static.jet` (2), `Comparability.jet` (3), `Liveness.jet` (2), `TypeRelations.jet` (2), `Calls/{Reflection,SharedOwner}.jet`, `Expressions/Expected.jet`, `Registration/Items.jet` |
| **Allocators** | `Arena` (5), `Bump` (2), `Fixed` (2) | **9** | `Effects/Checks.jet` (4), `Calls/Memory.jet` (1), `CoreHeads.jet` (1), `Expressions/Places.jet` (1), `Ownership/LocalObligations.jet` (1), `Statements/ContextBlocks.jet` (1) |
| **Secret wrapper** | `Secret` | **5** | `Calls/{Plugin,Reflection}.jet`, `CodecTraits.jet`, `CoreUsage.jet`, `Diagnostics.jet` |
| **Total guarded** | **21 active names** | **160** | **43 files** |

### 3.2 Adversarial Attacks

#### Attack 2.1 — `Tests/Guards/kernel_types.jet` has a 46-type blind spot (`CoreHeads.jet` = 308 references in 56 files)

- `Compiler/JetSema/Source/Sema/CoreHeads.jet` defines **55** `SEMA_CORE_*` constants via `#run core_type_head(...)` / `#run core_module_type_head(...)`, referenced **308 times across 56 Sema files**.
- Only **4** of those 55 (`Fixed`, `Instant`, `TempDir`, `ZonedDateTime`) appear in `KERNEL_TYPES_GUARDED`, and **5** (`Dyn`, `Pin`, `Decimal`, `Duration`, `Fraction`) appear in `KERNEL_TYPES_KERNEL`/`KERNEL_TYPES_LITERAL`.
- The remaining **46 ordinary Core types** (`AllocError`, `Clock`, `CompilerEvent`, `CompilerLowering`, `CompilerWrittenPart`, `ComputeError`, `Cursor`, `DispatchFailure`, `DispatchReport`, `DispatchState`, `core.reactive.Effect`, `EventScope`, `EventTrace`, `F64`, `HookDecision`, `HookOutcome`, `HTTPError`, `HTTPHandler`, `HTTPRequest`, `HTTPResponse`, `Layout`, `Loadable`, `Measurement`, `NamingCase`, `Path`, `PluginError`, `Quaternion`, `Signal`, `SourceLocation`, `SQL`, `Subscription`, `TaskFailure`, `Tensor`, `Reader`, `UIDropItem`, `UIIMEMode`, `UINode`, `UIShortcut`, `Vec3`, `Vec4`, `VJPRun`, `WebFormFieldSpec`, `WebFormInput`) are **completely invisible** to `Tests/Guards/kernel_types.jet`!
- In addition, `Compiler/JetSema/Source/Sema/Expressions/DomainOperators.jet:252-260` still matches `"Vec2" | "Vec3" | "Vec4" | "Mat3" | "Mat4"` and 15 SIMD lane names (`"F32x4"` .. `"U16x16"`) as raw string literals, completely unguarded.
- **Why this matters:** A blacklist of 26 hand-picked names cannot prove the role-trait law (*"every other Core type is reached through a trait it implements, a marker it declares, or its module identity"*). A contributor can introduce a new string match on `HTTPRequest`, `Clock`, or `Signal` and `kernel_types.jet` stays green.
- **Fix:** Generate the guarded set from **all exported Core type names** (or at minimum all `SEMA_CORE_*` heads in `CoreHeads.jet`) minus the closed 22+3 allow-list + an explicitly reviewed compiler-API allow-list (for reflection/compiler-hook types such as `CompilerEvent`/`CompilerLowering`/`ExprInfo`/`SourceLocation` that are part of the compiler's own metaprogramming ABI).

#### Attack 2.2 — `.new` still carries 33 guarded sites across 15 Sema files

`D-NEW-RETURN1=A` (E0181 retired; 0 live compiler hits) and `D-DOT-STATIC1=A` (leading-dot static method inference; c10 verified) landed. **However**, `"new"` / `NAME_NEW` still triggers special compiler behavior at **33 sites in 15 Sema files**. Auditing each site shows three distinct classes that cannot be lumped together:

1. **Kernel-carrier constructors (6 sites — keep only if kernel carriers stay compiler-typed, else move to Core declarations):**
   - `Calls/Static.jet:1058` (`Shared.new` → E1102 thread-confinement check: should trigger on `#Local` parameter-bound / crossing check of `Shared<T>`'s type parameter rather than matching `owner == "Shared" && method == "new"`).
   - `Scopes.jet:3883` (`Cell.new`), `SharedCycles.jet:845` (`NAME_NEW` with `shared_operand`), `Expressions/Constructors.jet:527` (`Atomic.new` builtin row), `Comptime/Fold.jet:97` + `Effects/Checks.jet:6629` + `Expressions/FieldRefs.jet:620` (`jet_std.JetShared.new`).
2. **Compiler-synthesized `NAME_NEW` AST rewrites (7 sites — genuine `.new` magic!):**
   - `Expressions/Constructors.jet:4392`, `Expressions/DomainOperators.jet:194,248`, `Expressions/Unary.jet:167,196`: endian carriers (`U16be`..`F64le`) synthesize `Carrier.new(value)` AST method calls during type checking. Should lower through an explicit constructor/conversion trait (`From<Native>`) or `TExpr` intrinsic rather than synthesizing calls to a magic method name `"new"`.
   - `Expressions/LoopValues.jet:444,866`: set comprehension `[loop ...]` synthesizes `Set.new()` by name. Should construct via a `FromIter` / `CollectionBuilder` trait or `Set{}` typed literal.
3. **Ordinary Core type `.new` special cases (7 sites — direct Pillar 5 violations):**
   - `Calls/Static.jet:2556` (`Clock.new` tags result `InternalTag.DeterministicClock`).
   - `Calls/Static.jet:1714` (`ExpiringSecret.new`) and `Calls/Core.jet:601` (`core.time.expiring.new`).
   - `Calls/Game.jet:124` and `BudgetSpecs.jet:441` (`Scene.new`).
   - `Comptime/Fold.jet:145` (`core.event.new`).
   - `CoreUsage.jet:1231` (`if method == NAME_NEW`).

**Proof gate for c3:** `Tests/Guards/kernel_types/ceilings.tsv` reaches **0 rows for `new`**, PLUS a golden + UI test showing a user struct whose static `new` returns an unrelated type compiles cleanly on O0/O1/O2 with zero special treatment.

#### Attack 2.3 — Restricting facts vs granting traits, and `CoreRoles.jet`'s `module_is_core` gate

- **Restricting facts must use the ratified markers (`#Local`, `#MoveOnly`, `#SingleUse`), never new member-less traits:**
  - `Core/Mem/Mem.jet:132,157,186,220` already marks allocators `#Local`.
  - Yet `Ownership/Copy.jet` still names `ProcessChild` and `TempDir` (2 rows in `ceilings.tsv`), and `TypeRelations.jet` still names `ProcessChild`, `TempDir`, `TempFile` (3 rows). Moving those to `#MoveOnly` / `impl Close` deletes all 5 rows and makes user resource types obey the exact same rules.
- **Granting facts must use traits with checked methods (never blank markers, which would be unsound under I1):**
  - **Codecs (`D-DYNDATA-ROLE1=A`):** `CodecTraits.jet` already dispatches `Encode`/`Decode` and `#Secret` field skipping (`CodecTraits.jet:71-76`), yet `CodecTraits.jet` still has 6 rows (`Date`, `DateTime`, `LocalDate`, `LocalTime`, `ZonedDateTime`, `Secret`) and `Registration/{Derives,LazyDerives}.jet` still have 14 rows for time types. Migrating canonical time types to ordinary `impl Encode` / `impl Decode` (with no special-case shortcuts in `Derives.jet`/`LazyDerives.jet`) closes c9 and deletes ~20 rows at once.
  - **Allocators:** `Arena`/`Bump`/`Fixed` (9 rows across `Effects/Checks.jet`, `Calls/Memory.jet`, `Expressions/Places.jet`, `Ownership/LocalObligations.jet`, `Statements/ContextBlocks.jet`, `CoreHeads.jet`) should read the declared `Allocator` trait impl and `#Local` marker rather than type names.
  - **File/stream iteration (`FileReader` 7 rows, `ForIn.jet` 2 rows):** Route through the Prelude iteration traits so any user reader gets the same `loop` and resource checking.
  - **Time arithmetic (`Instant` 25 rows in `Expressions/Binary.jet` and `DomainOperators.jet`):** `Instant - Instant -> Duration` and `Instant + Duration -> Instant` are ordinary operator trait impls (`impl Instant.Sub(Instant)`, `impl Instant.Add(Duration)`), not compiler arithmetic rules! Removing those eliminates the single largest type-name cluster in `ceilings.tsv` (25 uses).
- **`CoreRoles.jet:15` (`if !module_is_core(module_identity) { return "" }`)** is strictly for compiler-internal lowering hooks (`#Builtin.Role(.X)`). It must **not** be reused to implement user-facing role traits under c3, or user packages will remain second-class citizens.

#### Attack 2.4 — `Secret` wrapper vs `#Secret` value tag

- `CodecTraits.jet:71-76` already checks `#Secret` as a value tag (`TagMarker.User("Secret")`), recorded in `not_types.tsv`.
- Yet 5 `Secret` *type-name* uses remain in `ceilings.tsv` (`Calls/Plugin.jet`, `Calls/Reflection.jet`, `CodecTraits.jet`, `CoreUsage.jet`, `Diagnostics.jet`). Each must key on the `#Secret` tag declaration (or its `TagProtects.Secrecy` metadata) rather than the string `"Secret"`, so any user secrecy tag (`#FX(!Net) CardNumber: struct { impl Marker { sites: [.TypeUse], protects: .Secrecy } }`) receives identical wire-skipping, plugin-boundary, and reflection protection.

---

## 4. Part 3 — AST-Follows-Surface Internal Collapse

### 4.1 Live Inventory (`7b38e65d166`)

Unlike the Nov 27 checkout (which had 24 `Item` variants and a heap-boxed 36-variant `Stmt` enum), the live tree has:
1. **`Item` (`Compiler/JetFoundation/Source/AST/Items.jet:3-21`) — 17 variants:**
   `Func`, `Struct`, `Enum`, `Distinct`, `TypeAlias`, `UnitFamily`, `Trait`, `Tag`, `EffectDecl`, `Impl`, `Const`, `Test`, `ExternRust`, `Module`, `TemplateLoop`, `MarkerDecl`, `FactDecl`.
   - Target deletions (5 variants → **12 `Item` variants**):

| Variant to delete | Live hits / files (`Compiler`, `Jetpack`, `Tools`) | Current parser behavior on `7b38e65d166` |
|---|---|---|
| `Item.MarkerDecl` | 394 hits / 146 files | Surface is **already** `Name: struct { impl Marker { … } }`. Parser populates `StructDef.marker`, pushes a synthetic `TraitImplBlock{compiler_generated: true}` (`Markers.jet:169`), **and** emits a duplicate companion `Item.MarkerDecl` (`Effects.jet:68`). |
| `Item.EffectDecl` | 380 hits / 144 files | Surface is **already** `Name: struct { impl Effect { … } }` **or `Name: enum { … impl Effect { … } }`** (`Prelude/Effects.jet:30-120`). Parser populates `effect_impl` and emits companion `Item.EffectDecl` items (`Effects.jet:69-71`). |
| `Item.Tag` | 387 hits / 152 files | Surface is **already** `#FX(!…) Name: struct { impl Marker { sites: [.TypeUse], … } }`. `parser_tag_struct` (`Tags.jet:27-58`) replaces the `StructDef` with `Item.Tag(TagDef)`. |
| `Item.FactDecl` | 374 hits / 144 files | Surface is **already** `Name: struct { impl Fact { … } }`. `Markers.jet:561` stores `StructDef.fact`, and `Parser/Items.jet:318` replaces it with `Item.FactDecl`. |
| `Item.TemplateLoop` | 376 hits / 143 files | Top-level `#loop v in src { … }` (`Markers.jet:652-662`). Also duplicated inside `DeriveBodyItem.Loop` (`AST/Items.jet:683`). |
| *(Out of scope)* `Item.UnitFamily` | 412 hits / 155 files | **Keep.** Ratified `D-UNITFAMILY-FORM1=A` (`syntax-decisions.md:361-364`) keeps `UnitFamily` as-is. |

2. **`ASTStmtKind` (`Compiler/JetFoundation/Source/AST/Nodes.jet:272-309`) — 36 `#[Specified, Layout(U8)]` variants in flat SoA `ASTTables`:**
   - **520** `ast_stmt_kind` / `ast_over_stmt_kind` dispatch sites across **125 files**.
   - Target unification (**36 → 17 variants**):
     - **4 loop kinds → `ASTStmtKind.Loop`:** `While` (`ast_stmt_while` 101/39 + `ast_over_stmt_while` 58/21), `For` (121/40 + 79/22), `Loop` (98/40 + 58/22), `CountedLoop` (106/37 + 69/20).
     - **6 jump kinds → `ASTStmtKind.Jump`:** `Break` (14/6 + 14/8), `BreakValue` (52/24 + 27/13), `Continue` (12/5 + 14/8), `BreakLabel` (17/7 + 21/11), `BreakLabelValue` (51/23 + 32/15), `ContinueLabel` (14/5 + 20/10).
     - **12 marked-block kinds → `ASTStmtKind.Marked`:** `Unsafe` (95/39 + 55/21), `Impure` (84/34 + 47/17), `Reactive` (78/34 + 42/18), `Shield` (79/34 + 43/18), `Region` (86/35 + 48/19), `Policy` (83/35 + 46/18), `Layout` (85/35 + 45/18), `ContextBlock` (80/32 + 46/18), `Live` (79/34 + 43/18), `AssumeDet` (81/33 + 44/17), `Transact` (81/34 + 47/18), `Switched` (86/35 + 46/18).
   - **Total accessor call sites affected:** ~1,610 `ast_stmt_*` + ~998 `ast_over_stmt_*` calls, plus `Compiler/JetFoundation/Source/AST/{Nodes,Views,Overlay,Remap,Walk}.jet` (Views alone is 270 KB) and `Compiler/JetCodec/Source/SyntaxCodec.jet` (246 KB).

### 4.2 Adversarial Attacks

#### Attack 3.1 — Multi-leaf effects are `enum + impl Effect`, not `struct + impl Effect`

- The criterion text reads *"collapse `MarkerDecl`/`EffectDecl`/`Tag`/`FactDecl` into `struct + impl Role`"*.
- In `Compiler/Prelude/Effects.jet:30-120`, `Net`, `FS`, `FSInclude`, `Time`, `Rand`, `Env`, `State`, etc. are **`enum` declarations** with `impl Effect { ... }`; only leaf-less roots like `IO` (`Effects.jet:74`) are `struct`.
- **Consequence:** `EffectDecl` collapses into **`Item.Struct` or `Item.Enum` carrying `impl Effect`** (its existing `StructDef`/`EnumDef` node, simply stopping `parser_type_companions` at `Effects.jet:66-73` from emitting duplicate `Item.EffectDecl` items). Any pass that looks for effects only on `Item.Struct` will miss every multi-leaf effect in the Prelude and Core.

#### Attack 3.2 — `#loop` lives in THREE AST places, and `Item` has no `ComptimeBlock` variant

- Statement-level `#loop` **already** desugars into `ASTStmtKind.ComptimeBlock` at `Compiler/JetParser/Source/Parser/Statements.jet:2175-2183` with `is_template_loop: Bool`, and `Compiler/JetParser/Source/Formatter/Statements.jet:1333-1336` already prints it back as `#loop` when `is_template_loop && body.len() == 1`.
- **Two other `#loop` AST nodes remain:**
  1. `Item.TemplateLoop(ItemTemplateLoop)` (`AST/Items.jet:18,690`) for top-level `#loop`.
  2. `DeriveBodyItem.Loop` (`AST/Items.jet:683`) for `#loop` inside marker `expand` bodies and nested template loops (`Formatter/Items.jet:831-842`, `Markers.jet:665-668`).
- **The missing target:** `Item` (`AST/Items.jet:3-21`) has **no** `ComptimeBlock` variant. Deleting `Item.TemplateLoop` by desugaring `#loop` → `#run` requires choosing ONE concrete item-level representation:
  - **Option 1 (recommended):** Add one `Item.ComptimeBlock` (or unify `Item.TemplateLoop` into a single `Item.Comptime(body: [DeriveBodyItem], origin: ComptimeOrigin, span)`), and unify `DeriveBodyItem.Loop` into `DeriveBodyItem.Stmt(ASTStmtKind.ComptimeBlock)` carrying an explicit `ComptimeOrigin` (`RunBlock` vs `TemplateLoop(var, var_span, source)`).
  - **Trap if omitted:** Keeping `is_template_loop: Bool` without `ComptimeOrigin` loses `var_span` and forces `Formatter/Statements.jet:1336` to guess from `body.len() == 1`; dropping `Item.TemplateLoop` without an item-level `#run` carrier breaks every top-level `#loop` declaration.
- **Note on `#build`/`#here`/`#run fn`/`#run use`:** Verified on `7b38e65d166` — `#build`/`#here` are `ASTExprKind.ComptimeName` (`Nodes.jet:265`), `#run fn` is `Func.is_comptime`, and `#run use` is `ImportDecl.is_comptime`. None is a separate `Item`/`ASTStmtKind` variant, so none requires AST collapse.

#### Attack 3.3 — SoA `ASTTables` layout for `ASTStmtKind.Marked` and `#Unsafe` exactness

- The 12 marked-block kinds carry rich, heterogeneous typed payloads (`Unsafe.audit` for I1, `Policy.declarations`, `Region.name`, `ContextBlock.fields`, `Transact.implicit`, `AssumeDet.reason`, `Layout.mode`, `Switched.marker`).
- **Trap:** Storing only a raw `Marker` in `ASTStmtKind.Marked` would force `UnsafeObligations.jet`, `GateLedger.jet`, `PolicyLoad.jet`, `Statements.jet`, `Formatter/Statements.jet`, and `JetIR` to re-parse marker arguments, violating **I3 (Sema owns checks)** and regressing cold compile speed.
- **Requirement:** `ASTStmtKind.Marked` stores a compact `#[Specified, Layout(U8)] MarkedBlockKind` sub-tag in `stmt_a` (with typed payload in `stmt_b`/`extra` side pools) and exposes:
  - One uniform `ast_stmt_marked_body(tables, node) -> [StmtNode]` / `ast_stmt_marked_kind(tables, node) -> MarkedBlockKind` for passes that only walk children (liveness, divergence, flow, remap, walk, formatter spacing).
  - Direct typed accessors (including `MarkedBlockKind.Unsafe` → `UnsafeAudit`) so `UnsafeObligations.jet`, `GateLedger.jet`, and `Tools/Agent/UnsafeRatchet.jet` preserve exact audited-region spans with **identical** ratchet counts before and after.
- **Honest accounting:** Passes that ignore payloads collapse 12 match arms into 1; payload-inspecting passes dispatch on `MarkedBlockKind` instead of `ASTStmtKind`.

#### Attack 3.4 — Embedded `MarkerDecl` literals in `PreludeRows.jet` and `SyntaxCodec.jet` wire compatibility

- `Compiler/JetSema/Source/Sema/PreludeRows.jet` is generated and embeds **literal `MarkerDecl{...}` AST struct constructions** for every Prelude marker. Deleting `Item.MarkerDecl` and `MarkerDecl` without updating the `PreludeRows.jet` generator breaks stage-1 bootstrap immediately.
- `Compiler/JetCodec/Source/SyntaxCodec.jet` (246 KB) is generated by `Compiler/Toolchain/BodyCodec/Main.jet` (`SYNTAX_CODEC`, line 44). Deleting 5 `Item` variants and 19 `ASTStmtKind` variants renumbers every discriminant.
- **Requirement:** Regenerate `SyntaxCodec.jet` and `PreludeRows.jet` in the same commit, run `BodyCodec/Main.jet --check`, and confirm no stale cached `.jet` AST packets can decode under the renumbered discriminants.

#### Attack 3.5 — Early role-indexing pass and `compiler_generated: true` visibility

- Once `Item.MarkerDecl`, `Item.EffectDecl`, `Item.Tag`, and `Item.FactDecl` are deleted:
  1. `MarkerModules.jet`, `MarkerRules.jet`, `EffectVocabulary`, and `Taint.jet` all need to know which `Item.Struct`/`Item.Enum` items implement `Marker`, `Effect`, or `Fact` **before** body checking. Introduce **one early role-indexing pass** during registration so downstream passes query indexed role tables rather than re-scanning every `StructDef`/`EnumDef`'s `trait_impls`.
  2. `Compiler/JetParser/Source/Parser/Declarations/Markers.jet:169` marks the struct's `impl Marker` block `compiler_generated: true` because `StructDef.marker` previously printed it. Once `StructDef.marker` is deleted, that `TraitImplBlock` **is** the authored block: clear `compiler_generated: false` (or separate formatting origin) so `jet fmt`, `jet inspect`, and doc extraction do not hide or drop user-written `impl Marker` blocks.

---

## 5. Part 4 — `Docs/Spec/spec.md` Trim and CI Fenced-Block Guard

### 5.1 Live Inventory (`7b38e65d166`)

Progress already landed since Nov 27:
- `Docs/Spec/spec.md` went from 8,550 → **7,888 lines** across **31 `##` sections** (4 tool/package chapters were split to `Docs/Spec/Reference/{formatting-and-tests,build-and-language-tools,interactive-tools,packages-and-builds}.md`).
- Zero `D-*` decision IDs remain in `Docs/Spec/spec.md`.
- `Tools/Agent/SpecBlocks.jet` (506 lines) exists, shares its fence scanner with `Tools/Agent/CoreCoverage.jet:26`, is wired into `Tools/Agent/LaneCheck.jet:319` and `Tools/Agent/VerifyFull.jet:148`, and passes live (`73 jet blocks, 0 failed, 2/2 ignored`).

**Section-by-section bloat profile of live `Docs/Spec/spec.md` (7,888 lines; 624 lines citing E-codes or `Compiler/` internals):**

| Section (start line) | Lines | E-code lines | `Examples/` & `Tests/` paths | Internal `Compiler/` / crate refs | Action for c4 trim |
|---|---:|---:|---:|---:|---|
| `Lexical structure` (45) | 473 | 40 | 12 | 1 | Keep tokenization law; trim prose essays on marker/DSL/grammar rules that duplicate `Reference/metaprogramming.md` and `Compiler/JetFoundation/Data/Syntax/`. |
| `Core grammar` (518) | 85 | 0 | 0 | 1 | **Keep** (normative EBNF). |
| `Values` … `Physical dimensions` (603–2921) | 2,319 | 235 | 23 | 1 | Keep language contracts; cut exhaustive E-code enumerations and `Tests/UI/` test-suite rosters (e.g., lines 2446–2447). |
| `Ownership` … `Boundary crossings` (2922–3942) | 1,021 | 76 | 20 | 1 | Keep ownership/borrow/copy/crossing laws; cut `JetSemIndex` implementation notes (line 3300) and per-test path lists. |
| `Effect system` (3943) | 943 | 66 | 14 | 9 | Keep lattice/scope/mediation laws; cut `Compiler/JetFoundation/Source/Policy/EffectScope.jet` and SQL/RNG/Core-API tutorials that belong in `Reference/core-library.md` and `Compiler/Prelude/Effects.jet`. |
| `Expert memory tier` (4886) | 384 | 27 | 47 | 2 | Keep gate/sentry contract; delete short decision ID **`S58`** (`spec.md:4893`) and cut the 47 test-case paths and `CORE_MEM_GATE_TIERS` implementation prose (`spec.md:4908-4913`). |
| `Defined behavior` (5270) | 51 | 2 | 33 | 0 | Keep the normative contract table; drop or decouple the 33 volatile `.case` file paths if desired (durable behavior stays). |
| `Imports` … `Concurrency` (5321–6731) | 1,411 | 96 | 17 | 1 | Keep contracts; trim E-code lists and test-case pointers. |
| `Core library` (6732) & `FFI` (6826) | 676 | 26 | 28 | 4 | Keep boundary laws; move Core API details to `Reference/core-library.md`. |
| `Browser effects` … `Inline script dependencies` (7408–7820) | **413** | 16 | 1 | 0 | **Move out** to `Docs/Spec/Reference/` (Core web/term/args library surface & Jetpack inline-dep mechanics, not core language). |
| `Editions` … `Deliberately absent` (7821–7888) | 68 | 2 | 0 | 0 | **Keep** (after fixing Attack 4.2 contradiction). |

### 5.2 Adversarial Attacks

#### Attack 4.1 — Direct self-contradiction inside `Docs/Spec/spec.md`

- **Lines 7803–7808** (`## Inline script dependencies`):
  > *"On its first run, a reference to a package no local copy knows is fetched through the configured package registry on the same path as `jet fetch --lock`: the artifact is verified, ingested into the Hangar, copied to `.jet/inline-deps/<name>/<version>/` and locked in `stats.jet.lock`, with no `jet add` step."*
- **Lines 7867–7869** (`## Deliberately absent`):
  > *"The registry is not an inline-script source resolver. Manifest-less inline dependencies resolve from the local managed cache or fixture and fail with E1253 when absent."*
- Both paragraphs cannot be true simultaneously. Verify against `Jetpack/` implementation and delete the stale statement in the trim commit.

#### Attack 4.2 — 16 live `spec.md:<line>` source citations are already broken

`git grep -n 'spec\.md:[0-9]'` finds **16 real line-number citations** (plus 1 synthetic test fixture string in `Tests/Guards/ui_nodiag_census.jet:196`):
- `Compiler/JetCLI/Source/CLI/BuildWeb.jet:76`, `Compiler/JetCLI/Source/CLI/Host.jet:1571`, `Compiler/JetDriver/Source/Driver/Identity.jet:1286` — all three cite **`spec.md:4675`** for the `.jet_command` custom section. On `7b38e65d166`, `spec.md:4675` is a blank line inside **`## Effect system`** (`#FX` caps)!
- `Compiler/JetDriver/Source/Driver/Pipeline.jet:10582` (`spec.md:1764-1769`).
- `Compiler/JetSema/Source/Sema/Calls/ComputeModels.jet:96` (`spec.md:1306`).
- `Compiler/JetSema/Source/Sema/Expressions/Constructors.jet:3790-3791` (`spec.md:334-335`, `spec.md:518-519`).
- `Compiler/JetSema/Source/Sema/Expressions/Lambdas.jet:4520` (`spec.md:858-860`).
- `Compiler/JetSema/Source/Sema/Outputs.jet:91` (`spec.md:2115-2117`).
- `Compiler/JetSema/Source/Sema/Ownership/CopySites.jet:385,473` (`spec.md:1189`, `spec.md:1199`).
- `Core/HTTP/Server.jet:1176` (`Docs/Spec/spec.md:1928-1931`).
- `Tests/Cases/HTTPServerTLS/{ServerBindTLSValidatesFixtureBeforeBinding,ServerTLSBadCertIsJetVoiced}.fixture/run.jet:2` (`spec.md:1782-1787`).
- `Tests/Cases/MeasureSymbolicSpecialization/Fixtures/ComptimeResolvesADeclaredMeasureBinding/input.jet:1` & `Tests/UI/MeasureSymbolicSpecialization/comptime_resolves_a_declared_measure_binding.jet:1` (`spec.md:818, S76` — also carries short decision ID `S76`!).
- `Tests/Fixtures/shared_owner_topology.jet:11` (`Docs/Spec/spec.md:2384-2388`).
- `Tests/UI/copy_out_payload_owned_subject_ok.jet:1` (`spec.md:1189`).

Every one must be rewritten to a stable section heading (e.g., `Docs/Spec/spec.md#ownership-and-borrowing`) in the same trim batch, and a guard check should prevent new `spec.md:<digits>` citations.

#### Attack 4.3 — `spec.md` still leaks a short decision ID (`S58`) and 624 diagnostic/internal-implementation lines

- `Docs/Spec/spec.md:4893` reads `**S58 tier rule.** The two gates are S58...` — violates the spec's own rule against decision IDs in normative contracts.
- 624 lines cite E-codes, `Tests/` paths, or internal compiler crates (`JetSema`, `JetSemIndex`, `Compiler/JetFoundation/...`). Normative contracts belong in `spec.md`; diagnostic rows live in `Compiler/Prelude/Diagnostics.jet` and `Compiler/JetFoundation/Source/Registry/DiagnosticRows.jet`.

#### Attack 4.4 — `SpecBlocks.jet` hardcodes `SPLIT_PAGES` and duplicates `Doctests.jet`'s scanner

- `Tools/Agent/SpecBlocks.jet:36` hardcodes `SPLIT_PAGES: [String]{"Docs/Spec/Reference/packages-and-builds.md"}` (`DEFAULT_MAX_IGNORE: 2`). If the c4 trim moves the 413 lines of Browser/Terminal/CLI/Inline-package prose (which contain ```` ```jet ```` blocks, e.g. `spec.md:7749,7784`) into `Docs/Spec/Reference/`, those blocks silently drop out of CI unless `SPLIT_PAGES` is updated or `SpecBlocks.jet` discovers every `Docs/Spec/Reference/*.md` file that contains a `jet` fence.
- Also note: `Compiler/JetCLI/Source/CLI/Doctests.jet:43` still uses a separate fence scanner (`jet_cli_doc_discover_doctests`) rather than sharing the parser logic with `SpecBlocks.jet`.

---

## 6. Binding Cutover & Deletion List

No `#7061` build criterion closes while any row in its slice remains:

### Part 1 — Policy lattice repair (A1, A2)
- **Modify:** `Compiler/JetFoundation/Source/Policy/Policy.jet` (`policy_gate_widens`, add exhaustive pairwise `#Test`s).
- **Modify:** `Compiler/JetFoundation/Source/Policy/Gates.jet` (decouple `--gate name=allow` admission from `PolicyValue.Allow` bypass in `policy_gate_widens`).
- **Delete duplication:** `Jetpack/PackageModel/Source/Merge/FactLaw.jet:221-254` (`pkg_policy_gate_widens`, `pkg_policy_value_display`) — import from `jet_foundation`.
- **Modify:** `Compiler/JetDriver/Source/Driver/PolicyLoad.jet:89` (enclosing-span target chaining for all block-scoped keys including `PolicyKey.Runtime`) and emit function-level `#Runtime` declarations into `program.policy_declarations` (or validate in `Statements.jet:2031` with E0355 instead of silently ignoring).
- **Update:** `Docs/Spec/syntax-decisions.md:400` (`#Policy(checks: ...)`).
- **Add UI snapshots:** `Default -> Relaxed` widening refusal and nested `#Runtime(.Only) -> #Runtime(.NoEager)` widening refusal.

### Part 2 — Role-trait law & `.new` zero magic (c3, c9)
- **Drain `Tests/Guards/kernel_types/ceilings.tsv` from 90 rows (160 uses) to 0 rows:**
  - `new` (33 uses / 15 files): replace endian/Set `NAME_NEW` synthesis (`Constructors.jet:4392`, `DomainOperators.jet:194,248`, `Unary.jet:167,196`, `LoopValues.jet:444,866`), Core-type `.new` hooks (`Static.jet:1714,2556`, `Calls/Core.jet:601`, `Calls/Game.jet:124`, `BudgetSpecs.jet:441`, `Comptime/Fold.jet:145`, `CoreUsage.jet:1231`), and kernel-carrier `.new` checks (`Static.jet:1058`, `Scopes.jet:3883`, `SharedCycles.jet:845`, `Constructors.jet:527`, `Comptime/Fold.jet:97`, `Effects/Checks.jet:6629`, `FieldRefs.jet:620`).
  - Time types (55 uses): move `Instant` arithmetic to operator trait impls; move `Date`/`DateTime`/`LocalDate`/`LocalTime`/`ZonedDateTime` serialization to canonical `Encode`/`Decode` impls (closes c9).
  - Handles & allocators (35 uses): drive `ProcessChild`/`TempDir`/`TempFile`/`MappedFile`/`File*` from `#Local`/`#MoveOnly`/`#SingleUse`/`Close`/iteration traits; drive `Arena`/`Bump`/`Fixed` from `Allocator` trait + `#Local`.
  - Collections & tags (37 uses): drive `Set`/`ID` via collection/index/equatable traits; drive `Secret` from value-tag `TagProtects.Secrecy`.
- **Harden `Tests/Guards/kernel_types.jet`:** replace the 26-name blacklist with the complement of the 22+3 kernel/literal allow-list (plus an explicitly reviewed compiler-API ABI allow-list) and bring `CoreHeads.jet`'s 46 unguarded types + `DomainOperators.jet:252-260` under the ratchet.
- **Proofs:** O0/O1/O2 user-type twin goldens per role + UI snapshots + `new`-returns-non-owner golden + `jet test Compiler --profile guards`.

### Part 3 — AST-follows-surface internal collapse (c4)
- **Delete 5 `Item` variants** (`Compiler/JetFoundation/Source/AST/Items.jet:11,12,18,19,20`): `Tag`, `EffectDecl`, `TemplateLoop`, `MarkerDecl`, `FactDecl` (17 → 12; keep `UnitFamily`). Update ~150 files across `Compiler/`, `Jetpack/`, `Tools/`.
- **Delete companion emitters:** `Effects.jet:66-73` (`parser_type_companions`), `Tags.jet:27-58` (keep `StructDef` + `impl Marker`), `Parser/Items.jet:318` (keep `StructDef` + `impl Fact`). Fix `Markers.jet:169` `compiler_generated` handling.
- **Add one early role-indexing pass** in `JetSema/Source/Sema/Registration/` for `impl Marker` (struct), `impl Effect` (struct **and** enum), and `impl Fact` (struct).
- **Collapse `ASTStmtKind` from 36 → 17** (`Compiler/JetFoundation/Source/AST/Nodes.jet:272-309`): unify 4 loops → `Loop(LoopHead)`, 6 jumps → `Jump(JumpKind)`, 12 marked blocks → `Marked(MarkedBlockKind)`. Update `Views.jet`, `Overlay.jet`, `Remap.jet`, `Walk.jet`, `Parser/`, `Formatter/`, `JetSema/`, `JetSemIndex/`, `JetDriver/`, `JetCLI/`, `Jetpack/`.
- **Unify `#loop` → `#run`:** collapse `Item.TemplateLoop` and `DeriveBodyItem.Loop` into one comptime block representation carrying `ComptimeOrigin` so `Formatter/{Items,Statements}.jet` stays byte-identical on `#loop`.
- **Regenerate in the same commit:** `Compiler/JetCodec/Source/SyntaxCodec.jet` (via `Compiler/Toolchain/BodyCodec/Main.jet --write` then `--check`) and `Compiler/JetSema/Source/Sema/PreludeRows.jet`.
- **Add structural guard:** `#Test` pinning `Item` (12) and `ASTStmtKind` (17) variant counts.
- **Proofs:**
  - `jet Tools/Agent/UnsafeRatchet.jet --check` reports unchanged counts.
  - `jet Tools/Agent/FmtCorpus.jet --check` reports byte-identical formatting.
  - Repo-wide `jet check --keep-going` and `jet test Compiler --profile guards` pass with zero new failures.

### Part 4 — `Docs/Spec/spec.md` trim & guard (c4)
- **Move out** the 413 lines of Browser/Terminal/Typed-CLI/Inline-package/Inline-script mechanics (`spec.md:7408-7820`) to `Docs/Spec/Reference/`.
- **Trim** duplicated E-code inventories, `Tests/` rosters, and `Compiler/` internal paths from `spec.md`, keeping durable language contracts and pointing to live registries (`Compiler/JetFoundation/Data/Syntax/`, `Compiler/Prelude/`).
- **Delete** `S58` at `spec.md:4893` and resolve the inline-script-dependency contradiction (`spec.md:7803-7808` vs `spec.md:7867-7869`).
- **Rewrite** all 16 `spec.md:<line>` citations in `Compiler/`, `Core/`, and `Tests/` to section-heading links (and drop `S76` in the two `MeasureSymbolicSpecialization` comments).
- **Expand** `Tools/Agent/SpecBlocks.jet` to discover every `Docs/Spec/Reference/*.md` page containing `jet` fences rather than hardcoding `SPLIT_PAGES`, and tighten `DEFAULT_MAX_IGNORE` to match the actual count.
- **Proofs:**
  - `jet Tools/Agent/SpecBlocks.jet --check` exits 0 on trimmed `spec.md` + `Reference/`, and exits non-zero on a scratch corrupted fence.
  - `jet Tools/Agent/AgentDocFlags.jet --policy-only` exits 0.

---

## 7. Open Gaps Mapped to Criteria or Owner Ballots

Every finding from §§2–5 maps to one concrete action:

| Gap | Target | Owner Ballot or Criterion Action |
|---|---|---|
| **A1** (`policy_gate_widens` rejects `-> .Forbid`, permits `-> .Relaxed/.Skip/.Allow`, duplicated in `FactLaw.jet`) | `#7061` c2 follow-up criterion | **No ballot needed** (implementation defect against already-ratified tighten-only law). Attach as a criterion on `#7061` before closing. |
| **A2** (Nested `#Runtime(.Only) -> #Runtime(.NoEager)` not rejected with E0355) | `#7061` c2 follow-up criterion | **No ballot needed** (`Policy.jet:180` already states the rule). Attach as a criterion on `#7061`. |
| **A3a** (Expand `Tests/Guards/kernel_types.jet` beyond the 26-name blacklist to cover `CoreHeads.jet`'s 46 unguarded ordinary Core types and `DomainOperators.jet:252-260`) | `#7061` c3 | **Owner ballot or criterion amendment:** `D-ROLE-FACTS1=A` explicitly deferred non-§2.1 names (e.g., `HTTPRequest` on `#7077`) to follow-up work; decide whether c3 closes on the 26-name `ceilings.tsv == 0` alone or expands the guard to all Core exports minus the 22+3 + compiler-ABI allow-list. |
| **A3b** (7 kernel-carrier `.new` sites: `Shared.new`, `Cell.new`, `Atomic.new`, `JetShared.new`) | `#7061` c3 | **Criterion clarification:** clarify whether kernel-carrier `.new` checks move to trait/marker bounds on the kernel declaration or are explicitly exempt under the 22-carrier kernel allow-list (all 14 non-kernel `.new` sites — endian/Set synthesis and Core types — must hit 0 unconditionally). |
| **A4a** (`EffectDecl` collapses into `Item.Struct` **and** `Item.Enum` + `impl Effect`) | `#7061` c4 | **No ballot needed** (internal AST detail matching live `Prelude/Effects.jet`). Record explicitly in c4 build scope. |
| **A4b** (Unified `#loop` → `#run` target for `Item.TemplateLoop` + `DeriveBodyItem.Loop` with `ComptimeOrigin` for `jet fmt`) | `#7061` c4 | **No ballot needed** (internal AST detail, zero surface change). Pin `ComptimeOrigin` + `Item`/`ASTStmtKind` count guard in c4. |
| **A5a** (Inline script dependency contradiction: `spec.md:7803-7808` vs `spec.md:7867-7869`) | `#7061` c4 | **Verify against `Jetpack/` code**; if behavior is settled by a ratified decision, delete the stale paragraph; if unsettled, post a **short owner ballot**. |
| **A5b** (16 stale `spec.md:<line>` citations, `S58` at `:4893`, 413 lines of Core/CLI/package chapters, `SpecBlocks.jet` auto-discovery) | `#7061` c4 | **No ballot needed** (doc hygiene + guard hardening inside c4). |
