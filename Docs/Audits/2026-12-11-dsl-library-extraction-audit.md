# Pre-build adversarial audit: DSL/library extraction of `migration`, `protocol`, `validate`/`#Check`, constant-time IR checking, and external FFI bridges

- **Date:** 2026-12-11
- **Scope:** Card #7066, criterion 1 ("Pre-build adversarial audit in `Docs/Audits/` proving zero compile-time safety or diagnostic loss for extracting `migration`, `protocol`, `validate` into #7046 DSL/traits, constant-time IR checking into `Core/Crypto` compiler plugin, and external FFI libraries (`ForeignBridge` trait + DSL) out of the core compiler").
- **Base tree:** commit `7b38e65d166` (`dev`), read-only inspection. No compiler was built, modified, or executed for this audit; every file path, line number, line count, diagnostic code, and `.stderr` excerpt was read directly from the live worktree in this session.
- **Supersedes baseline of:** `Docs/Audits/2026-11-27-dsl-library-ffi-extraction-review.md`. Since 2026-11-27, the #7046 `DSL` + `ExpandItems` pipeline, `Core/Encoding/Validate.jet`, `Core/Encoding/Migration.jet`, `Core/Tasks/Protocol.jet`, `Core/States/States.jet`, `Compiler/JetTimingCheck/`, and the open `FFI` effect root (`parent: Unsafe`) with package kinds (`c.FFI`, `python.FFI`) have landed on `dev`. This audit evaluates the live tree against the zero-loss proof bar.

---

## 0. Verdict up front

**FAIL TO CERTIFY ZERO LOSS AS A WHOLE — PASS ON 1 OF 5, CONDITIONAL/DEFECTIVE ON 2 OF 5, BLOCKED/REJECTED ON 2 OF 5.**

An adversarial audit of the live 2026-12-11 tree **cannot** certify zero compile-time safety or diagnostic loss across all five extractions. While the #7046 `DSL` + `ExpandItems` extractions of `validate`, `migration`, and `protocol` have already deleted the legacy parser/AST special cases, inspecting the live code and UI snapshots exposes **three concrete regressions in `Migration`**, **one payload-ownership restriction in `Protocol`**, **no compiler-pass plugin seam for constant-time checking** (the live `#6893` seam loads runtime WebAssembly Components, not IR compiler passes), and **zero `ForeignBridge` trait/DSL machinery** with **9,155 LOC** of compiler-resident FFI code and three allowlisted FFI diagnostics still lacking UI baselines.

| # | Extraction | Live home on `dev` (`7b38e65d166`) | Verdict | Blocking findings |
|---|---|---|---|---|
| 1 | `validate` / `#Check` → `Validate` trait + `FieldChecks` | `Core/Encoding/Validate.jet` + `Compiler/JetSema/Source/Sema/Registration/Checks.jet` + `Refinement.jet` + `Core/Predicate/Predicate.jet` | **PASS (with hard `#Check` boundary)** | Zero safety or diagnostic loss for `validate {` → `Validate` + `FieldChecks`. `#Check` itself **must stay in sema** to preserve refinement proving (`E2433`–`E2435`), `TTypeDef.predicates`, schema publication, and property testgen. |
| 2 | `migration` → #7046 `Migration` DSL | `Core/Encoding/Migration.jet` (`DSL` + `ExpandItems`) + `Compiler/JetSema/Source/Sema/Migrations.jet` + `SchemaMigration.jet` | **FAIL (3 live regressions)** | **G-M1 (soundness/runtime):** `LazyDerives.jet:718` silently drops the entire migration decode chain when any `change` step omits `via` (`impl New.From(Old)`). **G-M2 (span loss):** all `E0910` step errors point at `#Codable(published)` instead of the offending migration step. **G-M3 (diagnostic noise):** generated `jet_serde_decode_current_*` / `jet_serde_migrate_*` emit spurious `Jet.UnusedPrivateFn` warnings. Snapshot E0910 checking cannot move to `KeyPath`/`FieldRef`. |
| 3 | `protocol` → #7046 `Protocol` DSL | `Core/Tasks/Protocol.jet` (`DSL` + `ExpandItems`) + `Core/States/States.jet` + `Compiler/JetSema/Source/Sema/Registration/ExpandItems.jet` | **PASS WITH 2 MINOR GAPS** | `#Linear` handles, typestate transitions (`E0150`/`E0151`/`E0174`), sender syntax (`E0154`), casing/collision checks (`E0357`), and `copied_from` spans for unknown field types hold. **G-P1:** `Protocol.jet:199` forces `.copy()` on every message field, rejecting move-only/`#Linear` payloads. **G-P2:** retired `#State` (`E0175`) teaching path is already absent from `Compiler/` and must be confirmed against its earlier ruling. |
| 4 | Constant-time IR checking → `Core/Crypto` compiler plugin | `Compiler/JetTimingCheck/` (statically linked compiler package); `Taint.jet`, `BuildMask.jet`, `Timing.jet`, `X64Select.jet`, `Web/Select.jet`, `HostTiming.jet` in core | **REJECT plugin move → BALLOT to ratify `JetTimingCheck` boundary** | **G-CT1:** No compiler-pass/IR plugin ABI exists (`PluginFacts.jet`/`PluginInterfaces.jet` only load runtime Wasm Component `.load(...)` exports). **G-CT2:** `#Secret`/`#Scrub`/`timing: .Fixed` are used outside `Core/Crypto` (`Core/DB/DB.jet`, `Core/Encoding/JSON.jet`, `Core/Sys/Sys.jet`, 145 `Tests/`/`Examples/` files); tying checking to a `Core/Crypto` plugin risks silent skip. **G-CT3:** Sema rules (`E0737`–`E0739`), masking (`BuildMask.jet`), `slot_fixed`, selection gating, `#Scrub` no-inline (`OptInline.jet:219`), and `E0744` must stay in core (I3/I9), so moving 559 lines of ICE-only tables adds a frozen public IR ABI for zero cognitive-surface reduction. |
| 5 | External FFI bridges (`C`, `Python`, `Rust`, `ForeignBridge` trait + DSL, `python.FFI` child of `Unsafe`) | `FFI` (`parent: Unsafe`) + package `c.FFI`/`python.FFI("ops")` live in sema; **9,155 LOC** in 16 compiler FFI files + 24 `impl Language` structs in `Core/Prelude/Prelude.jet` + Jetpack binders; **no `ForeignBridge` trait/DSL** | **BLOCK → criteria & ballots required** | **G-F1:** `ForeignBridge` trait and DSL do not exist. **G-F2:** 9,155 LOC of FFI parser/sema/IR/driver/CLI + 24 hard-coded `impl Language` roots remain in-toolchain. **G-F3:** `E3201`, `E3209`, `E3210` remain `left-only` in `Tests/diagnostics_coverage_allowlist.tsv:66-68` (no snapshot baseline). **G-F4:** Extracting bridges out of Core exposes internal `#Unsafe` gates to `deny: [Unsafe]` callers (`Effects.jet:209-212`), and built-in binders still publish bare `"FFI"` (`ForeignBinderEffectLeaves.jet:11`). **G-F5:** No library link-request or bridge-identity cache-key API; Python is an out-of-process scalar worker (`Tests/Cases/FFIPython/`), so in-process CPython requires GIL/refcount/isolation contracts; fallible close vs infallible `Close` (`Never!`) is unsettled. |

Every finding below maps to a binding criterion (§8) or owner ballot (§9).

---

## 1. Live baseline and inventory (`7b38e65d166`)

### 1.1 Retired grammar forms vs surviving compiler surfaces

A live search across `Compiler/` confirms that all three legacy block/item grammar forms from the 2026-11-27 review have already been deleted:

- `Item.Migration`, `Parser/Declarations/Migrations.jet`, `KW_MIGRATION`, `KW_RENAME`, `KW_ADD`, `KW_REMOVE`, `KW_CHANGE`: **0 hits in `Compiler/`**.
- `Item.ProtocolDecl`, `Parser/Declarations/Protocols.jet`, `Sema/Registration/Protocols.jet`, `KW_PROTOCOL`, `E0153`, `E0175`, `KW_STATE`: **0 hits in `Compiler/`**.
- `validate_block`, `Sema/Registration/Validate.jet`, `KW_VALIDATE_BLOCK`, `VALIDATE_CHECK_FN`: **0 hits in `Compiler/`**. (`Checked.sema_checked_validate_block_delegations` in `Compiler/JetSema/Source/Sema/Registration/Checked.jet:4147` validates trait-impl delegation blocks, unrelated to `validate {`.)
- `Compiler/JetFoundation/Data/Syntax/PackageFiles.jet:348-395` (`JET_KEYWORD_LIST`) contains none of the retired `migration`/`protocol`/`validate` words.

### 1.2 Live module footprint across the 5 audited areas

| Area | File(s) | Live LOC | Role |
|---|---|---|---|
| #7046 `ExpandItems` engine | `Compiler/JetSema/Source/Sema/Registration/ExpandItems.jet` | 638 | Hygienic item expansion, `members` nesting, `copied_from` span mapping, `expand_data()` binding |
| `Validate` + `#Check` | `Core/Encoding/Validate.jet` | 89 | `Validate` trait (`-[]>`), `ValidationError`, `FieldChecks<T>` with `KeyPath<T, F>` |
| `Validate` + `#Check` | `Compiler/JetSema/Source/Sema/Registration/Checks.jet` | 424 | Lowers `#Check` markers to `impl T.Validate`, emits `E2431`, `E2432`, `E0302` |
| `Validate` + `#Check` | `Compiler/JetSema/Source/Sema/Refinement.jet` | 375 | Compile-time `#Check` prover on construction/field-write (`E2433`, `E2434`, `E2435`) |
| `Validate` + `#Check` | `Core/Predicate/Predicate.jet` | 1,895 | Shared `PredicateInfo`, interval/logical prover (`prove`), SQL check lowering (`sql_check`) |
| `Migration` | `Core/Encoding/Migration.jet` | 538 | `Migration` (`impl DSL`, `impl ExpandItems`), `SchemaMigrationPlan`, `E0911` |
| `Migration` | `Compiler/JetSema/Source/Sema/Migrations.jet` | 206 | Reads `__jet_expand_data_*` `SchemaMigrationPlan` constants, computes historical JSON shapes |
| `Migration` | `Compiler/JetSema/Source/Sema/SchemaMigration.jet` | 291 | Snapshot comparison and all 10 `E0910` diagnostic builders |
| `Protocol` | `Core/Tasks/Protocol.jet` | 524 | `Protocol` (`impl DSL`, `impl ExpandItems`), emits `#Linear` handles + `States{...}`, `E0154`, `E0357` |
| `Protocol` | `Core/States/States.jet` | 380 | Core `States{...}` typestate DSL |
| Constant-time (core) | `Compiler/JetSema/Source/Sema/Taint.jet` | 4,162 | Shared taint/fixed-timing sema checker (`E0737`, `E0738`, `E0739`) + interprocedural walk |
| Constant-time (core) | `Compiler/JetIR/Source/BuildMask.jet` | 338 | Masked-branch and masked early-return IR code transform |
| Constant-time (core) | `Compiler/JetIR/Source/Timing.jet` | 262 | `ir_timing_marked`, `ir_timing_fixed`, `ir_timing_facts`, `ir_timing_check_selected` |
| Constant-time (component) | `Compiler/JetTimingCheck/Source/{Facts,IRRule,X64Table,Wasm32Table}.jet` | 559 | Read-only IR fixed rule (`176 + 55`) and x86-64 (`162`) / wasm32 (`166`) selected-code tables |
| Constant-time (tests) | `Compiler/JetTimingCheck/Tests/SeededMutation.jet` | 117 | Seeded `Div`/trapping-`Add`/unknown-target ICE regression tests on x86-64 and wasm32 |
| Plugin seam (`#6893`) | `Compiler/JetDriver/Source/Driver/PluginFacts.jet` + `Compiler/JetSema/Source/Sema/Registration/PluginInterfaces.jet` | 402 | Runtime Wasm Component `.load("...")` export inspection (`88 + 314`); **not** a compiler-pass hook |
| FFI (compiler CLI) | `Compiler/JetCLI/Source/CLI/{AuditForeign,Bindings,CHeaderBind,ForeignBind,ForeignLink,ImportBindings,RustForeign}.jet` | 3,685 | Foreign bind CLI, C header bind host, link orchestration, Rust cargo sandbox |
| FFI (compiler driver) | `Compiler/JetDriver/Source/Driver/{ForeignDeps,ForeignProviders,RustForeign,RustForeignSource}.jet` | 2,573 | Foreign provider assembly, overlay merge, Rust bridge planning & codegen |
| FFI (compiler core) | `Compiler/JetIR/Source/BuildForeign.jet` (`1,498`), `Compiler/JetSema/Source/Sema/Guest.jet` (`771`), `Compiler/JetSema/Source/Sema/InlineAssembly.jet` (`66`), `Compiler/JetParser/Source/Parser/Declarations/Foreign.jet` (`270`), `Compiler/JetRuntime/Source/FFICallback.jet` (`292`) | 2,897 | Total dedicated compiler FFI footprint across 16 files: **9,155 LOC** (note: `Compiler/JetSema/Source/Sema/Calls/Binder.jet`, 772 LOC, is general call-argument binding, not FFI — correcting the 2026-11-27 review's miscount) |

### 1.3 Live caller and UI-fixture counts

Measured by `git grep -l` and `ls` on `7b38e65d166`:
- `Migration{`: **34** files across `Tests/`, `Examples/`, `Core/`, `Compiler/`; **15** `Tests/UI/*migration*.jet` fixtures.
- `Protocol{`: **22** files across `Tests/`, `Examples/`, `Core/`, `Compiler/`; **6** `Tests/UI/*protocol*.jet` fixtures.
- `FieldChecks` / `#Check(`: **26** / **21** files across `Tests/`, `Examples/`, `Core/`, `Compiler/`; **8** `Tests/UI/*validate*.jet` fixtures plus **6** `Tests/UI/E2430..E2435*.jet` fixtures.
- `#Secret` / `#Scrub` / `timing: .Fixed`: **80** lines in 8 `Core/Crypto/*.jet` files (`Aead`, `Bignum`, `Block`, `Cipher`, `ConstTime`, `DES`, `MD`, `RSA`), plus **1** line each in `Core/DB/DB.jet`, `Core/Encoding/JSON.jet`, and `Core/Sys/Sys.jet`, and **145** files under `Tests/` and `Examples/`.

---

## 2. Extraction 1: `validate` / `#Check` → `Validate` trait + `FieldChecks`

### 2.1 Inventory of live safety checks and diagnostics

1. **Trait contract (`Core/Encoding/Validate.jet:25-33`, `Compiler/Prelude/Traits.jet:183-186`, `Compiler/JetFoundation/Source/Registry/OwnedTraitRows.jet:56-76`):**
   - `Validate: trait { validate: fn(self) -[]> ValidationError! }` is registered in `OWNED_TRAITS` with `role: "Validate"`, `pure: true`, `declared_in: "core.encoding.validate"`.
   - `ValidationError: struct { fields: [FieldError] }` preserves full error accumulation in check order (`[FieldError]`).
   - `FieldChecks<T>.check<F>(^^self, holds: Bool, at: KeyPath<T, F>, reason: String) -> FieldChecks<T>` validates field paths at compile time via `KeyPath<T, F>` (including nested chains `.address.city`) and consumes the builder (`^^self`).
   - Bare names `Validate`, `ValidationError`, `FieldChecks` load `core.encoding.validate` on demand (`Compiler/Prelude/Intrinsics.rows:114`).
   - Generated `Decode` dispatches through `owned_trait_for_role(OWNED_ROLE_VALIDATE)` (`Compiler/JetSema/Source/Sema/Registration/LazyDerives.jet:112,1070`), not an ad-hoc name check.
2. **Declarative `#Check` rules (`Compiler/Prelude/Markers.jet:138-142`, `Compiler/JetSema/Source/Sema/Registration/Checks.jet:132-265`):**
   - `sema_checks_expand` lowers struct/field `#Check(cond, "msg", at: .field)` markers into a generated `impl T.Validate` before registration (`Compiler/JetSema/Source/Sema/Registration/Items.jet:4495`) and publishes `SemaCheckRule` entries for reflection, schema snapshots (`Schema.jet:18,110`), property testgen (`Tests.jet:27,79,85`), and the refinement prover.
3. **Compile-time refinement prover (`Compiler/JetSema/Source/Sema/Refinement.jet:1-375`):**
   - Delegates implication/contradiction proofs to `core.predicate.prove` (`Core/Predicate/Predicate.jet`), verifying struct literals and field writes against `#Check` rules under dominating `if`/guard conditions (`Scopes.jet:1310`, `Assignments.jet:2346`, `Switches.jet:448,457,755`).
4. **Registered diagnostics and live UI snapshot coverage:**
   - `Jet.ImplEffectBoundExceeded` (impure `validate` impl): `Tests/UI/validate_impure_rule.{jet,stderr}` — verified live.
   - `E0302` (`Jet.UnknownField` on bad `at: .pwd` in `FieldChecks` or `#Check`): `Tests/UI/validate_unknown_field.{jet,stderr}`, `Tests/UI/validate_over_unknown_field.{jet,stderr}` — verified live.
   - `Jet.UnknownMethod` (calling retired `Validate.over(...)` on the trait, with Fix naming `FieldChecks.over(...)`): `Tests/UI/validate_over_on_the_trait.{jet,stderr,fixed.jet}` — verified live.
   - `E2430` (non-SQL predicate in `where`): `Tests/UI/E2430_predicate_where_not_sql.{jet,stderr}` — verified live.
   - `E2431` (`#Check` alongside hand-written `impl T.Validate`): `Tests/UI/E2431_check_beside_written_validate.{jet,stderr}` — verified live.
   - `E2432` (malformed `#Check` arguments / `at:` on field `#Check`): `Tests/UI/E2432_check_malformed.{jet,stderr}` — verified live.
   - `E2433` (unproved piecemeal field write breaking cross-field `#Check`): `Tests/UI/E2433_check_field_write_unproved.{jet,stderr}` — verified live.
   - `E2434` (unproved struct construction breaking `#Check`): `Tests/UI/E2434_check_construction_unproved.{jet,stderr}` — verified live.
   - `E2435` (construction/write statically proved to always break `#Check`): `Tests/UI/E2435_check_broken.{jet,stderr}` — verified live.

### 2.2 Adversarial attacks

1. **Zero-loss proof for `validate { ... }` extraction: HOLDS.** Purity (`-[]>`), field-path existence (`KeyPath<T, F>` → `E0302`), multi-error accumulation (`ValidationError{fields: [FieldError]}`), decode auto-run (`OWNED_ROLE_VALIDATE`), and migration guidance (`Validate.over` → `FieldChecks.over`) are all enforced with zero safety or diagnostic loss and full UI snapshot coverage.
2. **Hard boundary — `#Check` cannot be extracted into a #7046 value/item DSL without safety loss.** Unlike `validate { ... }`, `#Check` feeds four compiler-side consumers that require typed AST/expression knowledge during typechecking: (a) `Refinement.jet` needs dominating `if`-guard facts (`SemaRefinementGuard`) from `Scopes.jet`/`Switches.jet` and field-assignment sites (`Assignments.jet:2346`) to emit `E2433`/`E2434`/`E2435`; (b) `TTypeDef.predicates` exposes canonical predicate source to reflection and `jet prove --lens solver`; (c) `Schema.jet:110` pins `#Check` lines into `.jet/cache/schema/` snapshots; (d) `Tests.jet:79-85` uses `#Check` rules to draw valid property-test inputs. Moving `#Check` out of sema would drop compile-time construction/write checking (`E2433`–`E2435`), violating zero compile-time safety loss.
3. **Verdict for Extraction 1:** **PASS** at the live boundary (`Validate`/`FieldChecks` in `Core/Encoding/Validate.jet`, shared prover in `Core/Predicate/Predicate.jet`, `#Check` registration + refinement hook in sema). Do not attempt to move `#Check` out of sema.

---

## 3. Extraction 2: `migration` → #7046 `Migration` DSL

### 3.1 Inventory of live safety checks and diagnostics

1. **Library DSL (`Core/Encoding/Migration.jet:52-146,376-498`):**
   - `Migration: struct` implements both `DSL` (`parse`, `highlight`, `build`) and `ExpandItems` (`Data: SchemaMigrationPlan`, `expand_items`, `expand_data`).
   - Lexing/parsing validates `record <Type>` and step verbs (`rename`, `add`, `remove`, `change`), emitting `E0911` (`UnknownMigrationVerb`) at the offending verb's exact byte span (`Core/Encoding/Migration.jet:466-474`).
   - `expand_items` generates private helper functions (`priv migrate_<record>_<field>_<idx>`) for `add` defaults and `change ... via { ... }` converters, using `copied`/`copied_from` spans so type/expression errors inside defaults and converters point at the written literal (`Core/Encoding/Migration.jet:118-134`).
   - `expand_data` binds `SchemaMigrationPlan` into a private comptime constant `__jet_expand_data_<Binding>` (`Compiler/JetSema/Source/Sema/Registration/ExpandItems.jet:81-83,620-632`).
2. **Compiler-resident schema checks (`Compiler/JetSema/Source/Sema/Migrations.jet`, `SchemaMigration.jet`):**
   - `sema_migration_plans` (`Migrations.jet:103-114`) decodes `__jet_expand_data_*` constants of type `SchemaMigrationPlan`.
   - `check_schema_migrations` (`SchemaMigration.jet:41-202`) compares each `#Codable(published)` struct against `.jet/cache/schema/<Type>.snapshot` and emits `E0910` (`Jet.BreakingSchemaChange`) across 10 distinct failure modes (`SchemaMigration.jet:214-252`): dropped field without `remove`/`rename`, changed field type without `change`, `change` without inline `via` or `impl New.From(Old)`, added field without `add`, `remove` of still-present field, `add` of already-published field, `change` type mismatch against snapshot/struct, `add` declared-type mismatch against struct, `add` field type not `Decode` for decode-only struct, and unknown field referenced by any verb.
   - `LazyDerives.jet:713-750` and `Core/Encoding/Codable.jet:581-626` generate historical-shape decode walkers (`jet_serde_decode_current_<T>`, `jet_serde_migrate_<T>`, plus `*_stored_*` variants for `#Secret` structs).
   - `Compiler/JetSema/Source/Sema/Calls/DataFilterSQL.jet:186` checks `sema_migration_plans_for` for migrated table types.

### 3.2 Adversarial attacks — 3 concrete live regressions found

1. **G-M1 (CRITICAL SOUNDNESS / RUNTIME REGRESSION): `change` via `impl New.From(Old)` passes E0910 but silently disables the entire decode migration chain.**
   - `Core/Encoding/Migration.jet:12` states: "`change` without `via` converts through an `impl New.From(Old)` in scope."
   - `Compiler/JetSema/Source/Sema/SchemaMigration.jet:172-182` accepts a `change` step with `step.helper == ""` whenever `impl New.From(Old)` exists in scope.
   - **Yet `Compiler/JetSema/Source/Sema/Registration/LazyDerives.jet:713-722` contains:**
     ```jet
     loop plan in plans {
         loop step in plan.steps {
             if step.verb == "change" && step.helper == "" { return [SemaMigrationPlan]{} }
         }
     }
     ```
   - And `Core/Encoding/Codable.jet:589-618` unconditionally calls `__call(mig_op.helper, jet_serde_old_value.copy())`, with no fallback to `New.from(...)`.
   - **Consequence:** Any `#Codable(published)` record using `change field: Old -> New` (without `via`) passes `jet check` / E0910 cleanly, and then **silently generates NO historical-shape decode walker** — not even for other `rename`/`add`/`remove` steps in the same `Migration`! Old data on disk fails to decode at runtime.
   - **Why existing tests missed it:** `Tests/UI/migration_change_impl_ok.jet` constructs a current-shape `Order` (`Order{id: 1, note: Label{text: "rush"}}`) and never decodes an old-shape JSON payload!
   - **Root fix:** Have `Core/Encoding/Migration.jet:121-130` emit a generated converter helper `priv migrate_<record>_<field>_<idx>: fn(old: <Old>) -> <New> Never! { <New>.from(old) }` when `verb == "change"` and `expr == ""` (preserving `copied_from` spans for `from_type` and `to_type`), remove the `step.helper == ""` early-return bailout at `LazyDerives.jet:718`, and add a cross-tier (`O0`/`O1`/`O2`) runtime decode test over old-shape JSON.

2. **G-M2 (DIAGNOSTIC SPAN REGRESSION): E0910 loses per-step spans and points every step error at `#Codable(published)`.**
   - `Core/Encoding/Migration.jet:31-42` (`SchemaMigrationStep`) stores only `from_type_at`, `to_type_at`, and `expr_at`, omitting `step_span`, `field_span`, and `to_span`.
   - `Compiler/JetSema/Source/Sema/Migrations.jet:26-33` (`SemaMigrationStep`) drops all byte offsets completely.
   - `Compiler/JetSema/Source/Sema/SchemaMigration.jet:82` computes one coarse `span: definition.published_schema_span.copy() ?? definition.name_span` and reuses it for all step-contradiction errors (`SchemaMigration.jet:100,103,111,116,122,128,136,139,180`).
   - Live proof in `Tests/UI/migration_steps_contradict_shape.stderr:19-45`: three distinct offending steps inside `AccountHistory: Migration{ ... }` (`remove legacy_id`, `add legacy_id`, `change name: Bool -> Int`) all highlight line 6 `#Codable(published) Account: struct {` instead of the step lines inside the `Migration` literal.
   - **Root fix:** Carry `field_span` (and `to_span`/`type_span`) offsets on `SchemaMigrationStep` relative to the literal's raw span, resolve them in `Migrations.jet` via the binding's raw literal start offset, and pass each step's exact span to `SchemaMigration.jet:95-144` and `:180`.

3. **G-M3 (DIAGNOSTIC NOISE REGRESSION): Compiler-generated serde migration helpers emit spurious `Jet.UnusedPrivateFn` warnings.**
   - Live proof in `Tests/UI/migration_steps_contradict_shape.stderr:1-17`:
     ```text
     Warning: Jet.UnusedPrivateFn: Private function `jet_serde_decode_current_Account` is never called or used as a value.
       --> Tests/UI/migration_steps_contradict_shape.jet:11:17
     Warning: Jet.UnusedPrivateFn: Private function `jet_serde_migrate_Account` is never called or used as a value.
       --> Tests/UI/migration_steps_contradict_shape.jet:11:17
     ```
   - `LazyDerives.jet:740-760` stamps generated migration helpers with the binding's spans (`plans[0].name_span`, `plans[0].span`) without suppressing unused-private-function warnings when the enclosing file never invokes `.decode(...)`. Users see compiler-internal names (`jet_serde_decode_current_*`, `jet_serde_migrate_*`) leaked as warnings on their `Migration{` line — violating I2's hidden-internals principle and adding diagnostic noise absent before extraction.
   - **Root fix:** Mark `jet_serde_decode_current_*` and `jet_serde_migrate_*` (and their `*_stored_*` twins) `compiler_generated = true` in `LazyDerives.jet` and ensure the unused-private-function lint skips `compiler_generated` functions.

4. **Hard boundary — snapshot comparison (`SchemaMigration.jet`) stays in sema/driver.**
   - `rename old -> new` and `remove legacy_id` name **historical** fields that no longer exist on the current struct; `KeyPath<Model, T>` / `FieldRef` can only name current stored fields. The sole authority for historical fields is `.jet/cache/schema/<Type>.snapshot` (read by the driver and tracked as a build input). Moving `SchemaMigration.jet` (291 LOC) out of sema would require comptime filesystem reads plus explicit snapshot cache-key tracking, for no safety gain. Keeping syntax/expansion in `Core/Encoding/Migration.jet` and snapshot verification in `SchemaMigration.jet` is the right split once G-M1, G-M2, and G-M3 are fixed.

5. **LSP rename risk (unverified in this audit):** Current-field names in `Migration{ ... }` (`rename old -> new`, `add field`, `change field`) are parsed from raw DSL text, not Jet `KeyPath` holes. LSP rename of a struct field will not automatically update `Migration{ ... }` unless LSP integrates `Migration` semantic tokens or `KeyPath` holes.

---

## 4. Extraction 3: `protocol` → #7046 `Protocol` DSL

### 4.1 Inventory of live safety checks and diagnostics

1. **Library DSL + item expansion (`Core/Tasks/Protocol.jet:53-212`, `Compiler/JetSema/Source/Sema/Registration/ExpandItems.jet:517-638`):**
   - `Protocol: struct` implements `DSL` and `ExpandItems` (`Data: Unit`).
   - `protocol_parse` validates sender direction (`client:` / `server:` → `E0154` `Jet.ProtocolLineMissingSender` at the offending token, replacing the old allowlisted `E0153`), PascalCase message names and snake_case field names (`E0357`), reserved member name collisions (`Client`, `Server`, `Link`, `Wire`), and `self` field-name collisions.
   - `expand_items` generates message structs (`Name.<Msg>`), `Name.Wire`, `Name.Link`, and `#Linear` handles `Name.Client` and `Name.Server` carrying `States{ S0 -> S1; ... }` (`Core/States/States.jet`).
   - `ExpandItems.jet:597-600` remaps `copied`/`copied_from` spans so type errors in user-written message fields point directly at the user's `Protocol{ ... }` line (`Tests/UI/protocol_unknown_field_type.stderr:4-5`: `client: Hello(version: Nonexistent)`).
   - `ExpandItems.jet:539-551` (`sema_expand_items_state_types`) rewrites state types on generated items and on written functions naming generated handle states (`^^Payment.Client.S0`).
2. **Core safety enforcement (all preserved in sema):**
   - Linearity (`#Linear`): unconsumed or discarded handle is rejected (`Tests/UI/protocol_out_of_order.stderr:1-8`: `Jet.ValueThrownAway`).
   - Out-of-order message send/receive (`E0150` `Jet.TypestateWrongState`): `Compiler/JetSema/Source/Sema/Typestate.jet:1025-1050`; live snapshot `Tests/UI/protocol_out_of_order.stderr:19-26` (`Charge needs Payment.Client.S2, but h1 is Payment.Client.S1`, with Fix `Moves from Payment.Client.S1: recv_Ack`).
   - Unknown state (`E0151`) and undeclared state transition (`E0174`): `Compiler/JetSema/Source/Sema/Registration/StateFacts.jet:215-445`.
   - Sender error (`E0154`): `Tests/UI/protocol_bad_endpoint.stderr:1-9`.
   - `E0153` (formerly `left-only` in `Tests/diagnostics_coverage_allowlist.tsv`) has been cleanly retired and replaced by snapshot-covered `E0154`.

### 4.2 Adversarial attacks — 2 minor gaps found

1. **G-P1 (PAYLOAD OWNERSHIP REGRESSION RISK): `Protocol.jet:199` forces `.copy()` on every message field argument.**
   - `Core/Tasks/Protocol.jet:199` generates:
     ```jet
     values: [loop field in step.fields { "{field.name}: {field.name}.copy()" }]
     ```
   - Because generated send methods take read parameters (`step.fields` without `^^`) and emit `{field.name}.copy()`, a protocol message carrying a move-only (`#!Copy`, `impl Close`, or `#Linear`) payload cannot be sent — it fails copy-checking inside generated code instead of transferring ownership across the link.
   - **Fix / criterion:** Either document and test the `Copy`-payload boundary explicitly (with a user-facing diagnostic at the field type span), or accept `^^` move parameters on message send methods so move-only payloads transfer cleanly without hidden or forced `.copy()`.

2. **G-P2 (RETIRED DIAGNOSTIC CONFIRMATION): `#State` / `E0175` teaching path is gone from `Compiler/`.**
   - The 2026-12-03 addendum to the prior review recorded a ratification to keep the `E0175` teaching error for retired `#State`. On live `7b38e65d166`, `git grep E0175 Compiler/` returns **0 matches**. Confirm whether `E0175` was intentionally retired under the greenfield rule (ordinary unknown-marker diagnostic) or accidentally dropped, and align the criterion accordingly.

3. **Compile-time safety verdict for Extraction 3:** **Zero session-safety loss.** Linearity and typestate checking are identical to the former in-compiler expansion because `Protocol` expands into the exact `#Linear` + `States{...}` core primitives with preserved `copied_from` spans. Resolving G-P1 and confirming G-P2 completes certification.

---

## 5. Extraction 4: Constant-time IR checking → `Core/Crypto` compiler plugin

### 5.1 Inventory of the live 6-layer constant-time pipeline

The constant-time guarantee is enforced by six coupled layers — only Layer 4 and Layer 5 are isolated in `Compiler/JetTimingCheck/`:

| Layer | Live file(s) | LOC | What it enforces | Diagnostic / exit |
|---|---|---|---|---|
| 1. Sema taint & fixed-timing rules | `Compiler/JetSema/Source/Sema/Taint.jet` | 4,162 (shared) | Rejects `.Fixed` values steering branches/loops/indices/divs/shifts/indirect calls/`?`/`??` (`E0737`), held in `Int`/`Float` (`E0738`), or meeting checked `+`/`-`/`*` (`E0739`); interprocedural callee walk; derived `equal`/`compare` refusal | User errors `E0737`, `E0738`, `E0739` (UI snapshots verified in `Tests/UI/Taint/` and `Tests/Cases/Taint/`) |
| 2. Masked-branch & early-return lowering | `Compiler/JetIR/Source/BuildMask.jet` | 338 | Transforms total branches and total early returns over `.Fixed` values into branch-free masked selects | Codegen transform (must run in IR builder) |
| 3. Fixed-slot marking, flow, and optimizer barriers | `Compiler/JetIR/Source/Timing.jet` (`262`), `OptInline.jet:219`, `OptEntry.jet:175`, `OptReturnSlot.jet:446`, `OptSplit.jet:87` | ~300 | Computes `ir_timing_marked(f)`, fixed-point `ir_timing_fixed(f)`, read-only `TimingFacts` (`ir_timing_facts`), and blocks inlining `#Scrub` callees into public results (`OptInline.jet:219`) | Core IR invariant |
| 4. IR Lint fixed rule | `Compiler/JetIR/Source/Lint.jet:55,116,793,883-886` → `Compiler/JetTimingCheck/Source/IRRule.jet` | 55 | Runs after IR build and every optimizer pass (verify mode) on `ir_timing_marked(f)` functions; rejects fixed branches, divs, shift amounts, trapping word arithmetic, fixed addresses, fixed indirect calls | ICE (exit 101, rule `timing.fixed`) |
| 5. Selected-instruction validators + selection gating | `X64Select.jet:5599,6199,6620`, `Web/Select.jet:136,183,1738` → `Compiler/JetTimingCheck/Source/{Facts,X64Table,Wasm32Table}.jet` | 504 | Gated by `ir_timing_marked(f)` (zero cost on unmarked functions); validates x86-64 DOIT instruction log and CT-Wasm opcodes; **fail-closed ICE** on any unregistered target (`Facts.jet:139-141`) | ICE (exit 101); seeded mutation tests in `Compiler/JetTimingCheck/Tests/SeededMutation.jet` |
| 6. Host admission | `Compiler/JetRuntime/Source/HostTiming.jet`, `JetIR/Source/Build.jet:2759,2847`, `JetDriver/Source/Driver/Pipeline.jet:1078-1094` | ~100 | Runtime DOITM host check under `policy.harden`; compile-time refusal for hardened wasm32/web targets | User error `E0744` (`Tests/UI/FixedTimingUnconfirmedTarget/`) |

### 5.2 Adversarial attacks — why extracting into a `Core/Crypto` compiler plugin FAILS proof

1. **G-CT1 (MISSING MECHANISM — `#6893` IS NOT A COMPILER-PASS PLUGIN SEAM):**
   - Inspecting `Compiler/JetDriver/Source/Driver/PluginFacts.jet` (88 lines) and `Compiler/JetSema/Source/Sema/Registration/PluginInterfaces.jet` (314 lines) confirms that the live plugin seam inspects **runtime WebAssembly Component** artifacts named in user `.load("...")` calls (`jet_plugin_component_exports`) so sema can type-check runtime calls into guest components.
   - There is **no compiler-pass plugin loader, no IR-pass hook API, and no `Core/Crypto` compiler plugin mechanism** anywhere in `Compiler/JetDriver/` or `Compiler/JetIR/`.
   - Meanwhile, the actual architectural split that *already* landed is `Compiler/JetTimingCheck/` (`package.jet` lines 1-16): a separate, version-locked path dependency of `JetIR` and `JetWeb` that receives read-only `TimingFacts` + `TimingCode` and returns `[TimingViolation]`.

2. **G-CT2 (SILENT-SKIP SOUNDNESS HAZARD IF TIED TO `Core/Crypto`):**
   - Live grep of `Core/` shows `#Secret` / `#Scrub` / `timing: .Fixed` is **not** confined to `Core/Crypto`:
     - `Core/Crypto/`: 80 lines across 8 files (`Aead`, `Bignum`, `Block`, `Cipher`, `ConstTime`, `DES`, `MD`, `RSA`)
     - `Core/DB/DB.jet`: 1 line
     - `Core/Encoding/JSON.jet`: 1 line
     - `Core/Sys/Sys.jet`: 1 line
     - `Tests/` + `Examples/`: 145 files (many defining custom `timing: .Fixed` tags without importing `Core/Crypto`!)
   - If the IR/selected-code validator lived in a `Core/Crypto` compiler plugin loaded only when a package depends on `Core/Crypto`, then any package declaring a custom `timing: .Fixed` tag (or using `Core/DB`, `Core/Encoding`, `Core/Sys`) without depending on `Core/Crypto` would **silently skip** Layers 4 and 5 — violating zero compile-time safety loss and AGENTS.md's prohibition on proofs that skip.
   - Preventing silent skip requires the core compiler to fail closed whenever `ir_timing_marked(f)` is true and no validator is registered — which means the core compiler must still mandate and know the validator, defeating optional plugin decoupling.

3. **G-CT3 (ZERO COGNITIVE SIMPLIFICATION + FROZEN PUBLIC IR ABI + COLD-COMPILE REGRESSION):**
   - Layers 1, 2, 3, 6, and selection gating (`X64Select.jet:5599,6199`, `Web/Select.jet:136`) **cannot** move out of core: I3 requires sema to own user diagnostics (`E0737`–`E0739`), `BuildMask.jet` transforms IR codegen, `OptInline.jet:219` enforces `#Scrub` no-inline in the core optimizer, and `Docs/Spec/Reference/constant-time.md` already moved the spec text out of core `spec.md`.
   - Moving the remaining **559 LOC** of `Compiler/JetTimingCheck/` out of the compiler into a dynamic `Core/Crypto` compiler plugin would:
     - remove **zero** user-facing concepts, keywords, markers, or diagnostics;
     - invent a brand-new compiler-pass plugin ABI (violating I8's 1-in-1-out rule) and freeze internal `TimingOp`/`X64EmitRow`/Wasm-opcode representations as a public versioned contract (the GCC/LLVM pass-plugin trap);
     - incur cross-component serialization overhead on every marked function per optimizer pass if hosted over WebAssembly (`JetPlugin`), threatening the 30M LOC/s cold-compile gate.

4. **Recommendation & ballot:** **REJECT** moving `JetTimingCheck` into a dynamic `Core/Crypto` compiler plugin. Ratify the live `Compiler/JetTimingCheck/` read-only component boundary (`Facts.jet`/`IRRule.jet`/`X64Table.jet`/`Wasm32Table.jet` + `Docs/Spec/Reference/constant-time.md`) as the permanent design, preserving fail-closed target enforcement (`Facts.jet:139-141`), zero overhead on unmarked functions (`Timing.jet:165`), and seeded-mutation ICE parity (`SeededMutation.jet`).

---

## 6. Extraction 5: External FFI libraries (`C`, `Python`, `Rust`, `ForeignBridge` trait + DSL, `python.FFI` child of `Unsafe`)

### 6.1 Inventory of live safety checks, compiler footprint, and diagnostics

1. **What has ALREADY moved to open/extensible machinery:**
   - **Open `FFI` root (`Compiler/Prelude/Effects.jet:165-177`):** The old 24-case `FFI` enum is gone. `FFI` is a single struct effect with `parent: Unsafe`, `irreversible: true`, `access: .Replaces`. Thus `-[!Unsafe]>` and `deny: [Unsafe]` automatically refuse every `FFI` and `<pkg>.FFI` call.
   - **Package-defined language effects (`Compiler/JetSema/Source/Sema/Effects/Library.jet:456-575`, `Checks.jet:4123-4158,7539-7546`):** A package declares `#Effect(parent: FFI) FFI: trait {}` and importers write `c.FFI`, `python.FFI`, or library-scoped `python.FFI("ops")`. Live proof in `Tests/Cases/Effects/language_package_declares_its_ffi_kind.case` and `Tests/Cases/Effects/python_ffi_library_scope.case` confirms:
     - `python.FFI("ops")` refuses `python.FFI("numpy")` (`Jet.EffectBoundExceeded`, `E0740`);
     - `-[!Unsafe]>` refuses `python.FFI("ops")` (`Jet.ProhibitedEffectReached`, `E0749`);
     - `-[!python.FFI("ops")]>` and `-[!python.FFI]>` refuse `python.FFI("ops")` (`E0749`);
     - package grant `allow: [IO, python.FFI("ops")]` refuses `python.FFI("numpy")` (`E0749`).
   - **Closed `#Close(close)` duplicate:** `Compiler/JetParser/Source/Parser/Declarations/Foreign.jet:205-229` now accepts only `#ABI` and `#Undo` on foreign declarations (not `#Close`), and `Docs/Spec/spec.md:6875` specifies `impl Close` as the sole resource-close mechanism.
   - **Open `Language` trait (`Core/Prelude/Prelude.jet:1759-1762`):** `Language: trait { root: String }` allows packages to declare import roots (`Compiler/JetDriver/Source/Driver/Loader/Namespaces.jet:672`).

2. **What STILL lives in the compiler and toolchain (9,155 LOC in `Compiler/` + 24 Prelude types + Jetpack binders):**
   - **24 hard-coded `impl Language` structs** in `Core/Prelude/Prelude.jet:1767-1910` (`GoLanguage`, `JavaLanguage`, ..., `CLanguage`, `CppLanguage`, `AsmLanguage`, `PyLanguage`, `OctaveLanguage`, `RustLanguage`, `JSLanguage`, `SwiftLanguage`), embedded into `CORE_LANGUAGE_ROOTS` (`Compiler/JetFoundation/Source/Registry/LanguageRoots.jet:7`) and locked in order to `Jetpack/PackageModel/Source/Foreign/Bridge/BinderDescriptor.jet:57` (`FOREIGN_LANGUAGE_COUNT`).
   - **Parser (`Compiler/JetParser/Source/Parser/Declarations/Foreign.jet`, 270 LOC):** Dedicated grammar for `extern rust "crate@ver" { ... }`, `#Import c.<lib>: module { ... }`, `#Bindgen c.<lib>.__bindgen__: module { ... }`, `#ABI`, `#Undo`, and callback transport digests.
   - **Sema (`Compiler/JetSema/Source/Sema/Guest.jet`, 771 LOC; `InlineAssembly.jet`, 66 LOC; `Registration/Checked.jet:720-735`):** C-safe type law (`E3202` pointer return, `E3203` non-C aggregate, `E3204`–`E3207` overlay/bindgen conflicts), Rust boundary type & `^`/`^^` `#Unsafe` gate (`E0701`, `E0702`, `E0705`), inline `#FFI(c)`/`#FFI(cpp)`/`#FFI(asm)` checks (`E3221`), `#Transact` irreversibility (`E0746`), and authority/grant checks (`E0749`, `E1220`, `E1221`).
   - **Driver (`Compiler/JetDriver/Source/Driver/{ForeignDeps,ForeignProviders,RustForeign,RustForeignSource}.jet`, 2,573 LOC):** C/C++ cache/overlay/metadata/provenance assembly, Rust bridge crate source generation and planning.
   - **IR & Runtime (`Compiler/JetIR/Source/BuildForeign.jet`, 1,498 LOC; `Compiler/JetRuntime/Source/FFICallback.jet`, 292 LOC):** C ABI lowering, string NUL-termination marshaling, managed C→Jet callback trampolines (abort-on-panic across C frames).
   - **CLI (`Compiler/JetCLI/Source/CLI/{AuditForeign,Bindings,CHeaderBind,ForeignBind,ForeignLink,ImportBindings,RustForeign}.jet`, 3,685 LOC):** Hard-coded dispatch table for 19+ languages in `ForeignBind.jet:70-120`, C header bind host (`CHeaderBind.jet`), native link orchestration (`ForeignLink.jet`), and sandboxed `bwrap`+`cargo` execution (`RustForeign.jet`, emitting `E0703`/`E0704`).
   - **Python today (`Tests/Cases/FFIPython/python_sidecar_binds_runs_and_launders_failure.case`, `Jetpack/PackageModel/Source/Foreign/Bridge/ScalarSidecar.jet`):** Out-of-process supervised worker over a compiled C static archive (`libjet_py_<pkg>.a`), carrying scalars only (`int`, `float`, `bool`) and publishing bare `-[FFI]>`.

3. **Minimal C ABI primitives that MUST remain in the core compiler even after full extraction:**
   - `#Layout(c)` / `#Layout(c, align(N))` (`Compiler/JetFoundation/Data/Syntax/PackageFiles.jet:301-310`; `E1104`, `E1119`).
   - Raw C-ABI function declarations and calling conventions (`BuildForeign.jet`, `Guest.jet`: `E3202`, `E3203`).
   - Typed link-request and bridge-identity cache-key seam in `JetDriver` (libraries cannot inject arbitrary linker flags or bypass cache invalidation on toolchain changes).
   - C→Jet callback trampolines and abort-never-unwind boundary (`Compiler/JetRuntime/Source/FFICallback.jet`, I1).
   - Core-recorded `#Unsafe` gate and root `FFI` effect floor on every raw extern call (a library can narrow/refine to `python.FFI("ops")`, never erase `FFI`/`Unsafe`), plus comptime refusal of foreign calls (I9).
   - Comptime target layout facts (`#build.target.layout.*`).

### 6.2 Adversarial attacks — 5 blocking gaps before extraction can proceed

1. **G-F1 (MISSING MECHANISM): `ForeignBridge` trait and DSL do not exist.**
   - Searching `Compiler/`, `Core/`, `Jetpack/`, and `Docs/` for `ForeignBridge: trait` or `trait ForeignBridge` returns **0 matches**. Only `ForeignBridgeError` (in `Jetpack/PackageModel/`) and a comment referencing "ForeignBridge's scalar sidecar law" (`Compiler/JetCLI/Source/CLI/RustForeign.jet:595`) exist.
   - Extracting C, Python, and Rust bridges into external `#7046` DSL libraries requires specifying and shipping the `ForeignBridge` trait, its interaction with `ExpandItems` (generating `extern` declarations + safe wrappers + provenance), and a typed driver hook for native link inputs and build-cache keys.

2. **G-F2 (DIAGNOSTIC PARITY GAP): 3 FFI diagnostics have NO UI snapshot baseline.**
   - `Tests/diagnostics_coverage_allowlist.tsv:66-68` lists **`E3201`**, **`E3209`**, and **`E3210`** as `left-only` (no UI snapshot renders them). Zero diagnostic loss cannot be proved for FFI extraction until those three codes have passing UI snapshots on the pre-extraction compiler (or are retired by explicit ruling).
   - All other FFI diagnostics (`E0701`–`E0705`, `E0746`, `E0749`, `E0756`–`E0759`, `E1220`, `E1221`, `E3202`–`E3208`, `E3211`–`E3223`) must retain their exact codes, what/why/fix text, and snapshot coverage across extraction (I4).

3. **G-F3 (VETTED-GATE & EFFECT-PUBLISHING SOUNDNESS):**
   - `Compiler/Prelude/Effects.jet:209-213` states: *"Core's gates are vetted and sealed, so calling Core reaches none."* Moving C, Python, or Rust bridges out of Core/compiler into external packages exposes every internal `#Unsafe` block inside those bridges to callers under `deny: [Unsafe]` or `-[!Unsafe]>`. Today `FFI` is already a child of `Unsafe` (`Effects.jet:173`), so `deny: [Unsafe]` already refuses FFI calls — **but** a library helper that uses `#Unsafe` for local marshaling without sealing will also leak bare `Unsafe` even when a caller grants `python.FFI("ops")`. Either marshaling runs over safe primitives + the single raw `extern` gate, or the owner must decide on a package-sealing mechanism (Ballot B4).
   - **Built-in binder mismatch:** `Jetpack/PackageModel/Tests/ForeignBinderEffectLeaves.jet:11` asserts `binder.effect_root == "FFI"` for all 24 built-in binders, and `Tests/Cases/FFIPython/python_sidecar_binds_runs_and_launders_failure.case:12` asserts generated Python bindings emit `-[FFI]>`, **not** `-[python.FFI]>`. Extracting Python/C/Rust into packages must migrate generated wrappers to `<pkg>.FFI("<lib>")` while ensuring the core extern primitive still records the unforgeable `FFI` floor.
   - **Package-identity anti-forgery:** `Compiler/JetSema/Source/Sema/Effects/Library.jet:491` keys library effects by `"{declared.package_identity}/{declared.name}"` (preventing name collision across two packages that both declare `FFI`), **but** `Core/Target/Target.jet:79,107` hard-codes the bare string `"c.FFI"` in target machine rows (`row [!Exec, !c.FFI]`). Once `c` is an external package, a target rule keying on the alias string `"c.FFI"` instead of `FFI` (or a capability trait) will drift whenever a user imports the C package under another alias or uses a second C bridge.

4. **G-F4 (LINK ORCHESTRATION & CACHE-KEY INTEGRITY):**
   - Today `ForeignLink.jet` (854 LOC), `ForeignProviders.jet` (1,527 LOC), `RustForeign.jet` (817 + 442 LOC), and `ScalarSidecar.jet` guarantee that every generated bridge archive is content-addressed over descriptor, source bytes, worker, runtime, native toolchain, and target (`Docs/Spec/spec.md:6845-6848`), preventing stale-archive reuse across toolchain upgrades.
   - An external `ForeignBridge` library running under `#7046` `DSL`/`ExpandItems` is pure (`-[]>`): it cannot spawn `cargo`, `cc`, `ar`, `pkg-config`, or `clang`, nor inject `-L`/`-l`/`.a` inputs into the linker. Extracting C/Python/Rust therefore requires a **typed build/link provider contract** in `JetDriver`/`Jetpack` (running with explicit `Exec`/`FS` build-stage authority, feeding bridge identity bytes into the driver's build cache key) before `ForeignProviders.jet`, `ForeignLink.jet`, and `RustForeign.jet` can be deleted.

5. **G-F5 (LANGUAGE-SPECIFIC SAFETY SURFACES — C, PYTHON, RUST):**
   - **C header binding:** `Jetpack/PackageModel/Source/Foreign/C/HeaderBinder.jet` skips unmappable C constructs and emits `E3208` rather than guessing (`spec.md:6902-6905`). Moving C out of first-party requires explicitly documenting the pure-Jet header parser's unsupported subset (macros, bitfields, `#pragma pack`, anonymous unions, flexible array members, variadics, LP64/LLP64 target typedefs) vs Clang-backed peers, and resolving whether `use m: "<lib>.h"` stays compiler syntax or becomes a `c.Header{...}` DSL.
   - **Python safety (worker vs in-process CPython):** Today's Python bridge is a crash-isolated, scalar-only out-of-process worker (`Tests/Cases/FFIPython/`). Moving to an external library with richer Python support must preserve the worker as the safe default and gate any in-process CPython embedding behind `#Unsafe` with (a) a GIL capability token (`^PyGIL`, acknowledging free-threaded CPython 3.13t), (b) distinct owned (`impl Close`, `#!Copy` decref) vs borrowed `PyObject` handles so I1 (no leaks, no use-after-free) holds, and (c) explicit finalization/crash-isolation semantics.
   - **Fallible foreign close:** `impl Close` (`close: fn(^^self) Never!`, `OwnedTraitRows.jet:121-138`) is infallible, whereas real C/Rust handles (`fclose`, `sqlite3_close`) can fail on close. Extracting bridges must settle one rule (e.g., explicit `finish: fn(^^self) -> Unit E!` + best-effort `Close` drop path) rather than silently swallowing errors or panicking.

---

## 7. Strongest peer designs (primary sources)

| Area | Peer design | What it proves for Jet | Primary source |
|---|---|---|---|
| Validation & error accumulation | Elixir `Ecto.Changeset` | Threading an accumulating builder (`FieldChecks`) collecting all `(field, reason)` pairs avoids short-circuit diagnostic loss while staying ordinary library code. | [HexDocs — `Ecto.Changeset`](https://hexdocs.pm/ecto/Ecto.Changeset.html) |
| Refinement / predicate checking | TypeScript `Effect.Schema` & Liquid Haskell | A single declarative predicate/schema value feeds runtime validation, OpenAPI/JSON schema, and property testgen (`Core/Predicate`), while compile-time refinement proving requires compiler-integrated guard facts (`Refinement.jet`). | [Effect Schema](https://effect.website/docs/schema/introduction) |
| Schema migrations | Rust `sqlx::migrate!` & `diesel_migrations` | Compile-time migration validation reads versioned disk snapshots as build inputs; historical deleted/renamed columns cannot be type-checked solely against current struct fields. | [`docs.rs/sqlx` `migrate!`](https://docs.rs/sqlx/latest/sqlx/macro.migrate.html), [`docs.rs/diesel_migrations`](https://docs.rs/diesel_migrations/latest/diesel_migrations/) |
| Session types / protocols | Rust `session_types` & Scribble | Type-level lists (`Send<T, Recv<U, Eps>>`) avoid codegen at the cost of opaque recursive generic errors; Scribble generates typed endpoints. Jet's `#7046` `ExpandItems` + `#Linear` + `States{...}` achieves Scribble's diagnostics with zero compiler protocol grammar. | [`docs.rs/session_types`](https://docs.rs/session_types/latest/session_types/) |
| Constant-time verification | Rust `subtle` / `ct-codecs` & CT-Wasm (POPL 2019) & Intel DOIT guidance | Library-only crates (`subtle`) cannot prove the backend did not emit secret-dependent branches or `DIV`; compiler-level IR + per-target selected-instruction validation (`JetTimingCheck`) is required, and `ct-codecs` confirms constant-time code spans encoding/network layers beyond crypto. GCC/LLVM pass plugins are the cautionary precedent for freezing internal IR ABIs. | [`docs.rs/subtle`](https://docs.rs/subtle/latest/subtle/trait.ConstantTimeEq.html), [`docs.rs/ct-codecs`](https://docs.rs/ct-codecs/latest/ct_codecs/), Watt et al. *CT-Wasm* (POPL 2019), Intel DOIT ISA Guidance (2022) |
| External FFI bridges | Rust `PyO3`, Rust `cxx`, Mozilla `UniFFI`, Zig `@cImport` | `PyO3` proves in-process CPython requires a GIL capability token (`Python<'py>`) and owned vs borrowed refcount types (`Py<T>`/`Bound<'py, T>`); `cxx` and `UniFFI` prove bridges can ship as external generators over a minimal C ABI boundary; Zig `@cImport` embeds Clang to handle C macros/bitfields/target typedefs, bounding what a pure-Jet parser can claim. | [`docs.rs/pyo3`](https://docs.rs/pyo3/latest/pyo3/), [`cxx.rs`](https://cxx.rs/), [UniFFI](https://mozilla.github.io/uniffi-rs/), [Zig `@cImport`](https://ziglang.org/documentation/master/#cImport) |

---

## 8. Binding criteria, cutover, and deletion list

Card #7066 cannot close while any item below remains open.

### 8.1 Extraction 1 (`validate` / `#Check`)
1. Keep `Core/Encoding/Validate.jet`, `OwnedTraitRows.jet` (`role: "Validate"`), `Core/Predicate/Predicate.jet`, `Compiler/JetSema/Source/Sema/Registration/Checks.jet`, and `Compiler/JetSema/Source/Sema/Refinement.jet` at the current boundary; record explicitly that `#Check` refinement proving (`E2433`–`E2435`) stays in sema.

### 8.2 Extraction 2 (`migration` — fix 3 live regressions)
2. **Fix G-M1:** Emit a converter helper calling `<New>.from(old)` in `Core/Encoding/Migration.jet` (or dispatch `impl From` in `Core/Encoding/Codable.jet`) for `change` steps without `via`, delete the silent bailout at `Compiler/JetSema/Source/Sema/Registration/LazyDerives.jet:718`, and add a cross-tier (`O0`/`O1`/`O2`) test that decodes old-shape JSON through a `change` + `impl From` migration.
3. **Fix G-M2:** Add per-step field/type byte offsets to `SchemaMigrationStep` (`Core/Encoding/Migration.jet`) and `SemaMigrationStep` (`Compiler/JetSema/Source/Sema/Migrations.jet`), and point every step-specific `E0910` diagnostic (`Compiler/JetSema/Source/Sema/SchemaMigration.jet:95-144,180`) at the offending step inside `Migration{ ... }` instead of `#Codable(published)`. Re-bless `Tests/UI/migration_*.stderr`.
4. **Fix G-M3:** Mark generated `jet_serde_decode_current_*` and `jet_serde_migrate_*` (and `*_stored_*`) helpers `compiler_generated = true` in `LazyDerives.jet:752-760` and eliminate the spurious `Jet.UnusedPrivateFn` warnings from `Tests/UI/migration_steps_contradict_shape.stderr` and sibling fixtures.

### 8.3 Extraction 3 (`protocol`)
5. **Resolve G-P1:** Either support move-only/`#Linear` message payloads in `Core/Tasks/Protocol.jet:199` (via `^^` send parameters instead of forced `.copy()`), or explicitly enforce and UI-test the `Copy`-payload rule at the user's field type span.
6. **Confirm G-P2:** Confirm on Tower whether retired `#State` (`E0175`) stays deleted (greenfield unknown-marker rule) or must be restored.

### 8.4 Extraction 4 (constant-time IR checking)
7. Resolve Ballot B1. If B1 ratifies the live `Compiler/JetTimingCheck/` component boundary (recommended), close criterion 4 against `Compiler/JetTimingCheck/` (`Facts.jet`, `IRRule.jet`, `X64Table.jet`, `Wasm32Table.jet`, `Compiler/JetTimingCheck/Tests/SeededMutation.jet`) and `Docs/Spec/Reference/constant-time.md` with zero new compiler-pass plugin ABI.
8. If B1 instead mandates a dynamic `Core/Crypto` compiler plugin, first specify and ship a read-only, pure, fail-closed compiler-pass hook ABI in `JetDriver`/`JetIR` that (a) short-circuits in core when `!ir_timing_marked(f)`, (b) fails closed (never silently skips) when `Core/Crypto` is not a dependency, (c) preserves `SeededMutation.jet` ICE parity on x86-64 and wasm32 across all 80 `Core/Crypto` lines + `Core/DB`/`Core/Encoding`/`Core/Sys` + 145 `Tests/`/`Examples/` files, and (d) passes a before/after cold-compile `jet perf` check.

### 8.5 Extraction 5 (external FFI libraries)
9. **Close allowlist gaps before extraction (G-F2):** Add passing UI snapshots for `E3201`, `E3209`, and `E3210` and remove their rows from `Tests/diagnostics_coverage_allowlist.tsv:66-68`.
10. **Design and ratify `ForeignBridge` + build/link seam (G-F1, G-F4):** Define the `ForeignBridge` trait + `#7046` DSL surface and the typed driver link-request + bridge-identity cache-key API (Ballots B2–B5).
11. **Preserve minimal C ABI floor in core:** Retain `#Layout(c)`, raw C-ABI extern lowering (`BuildForeign.jet`), C-safe signature checking (`Guest.jet`: `E3202`, `E3203`), C→Jet callback trampolines (`FFICallback.jet`), core-recorded `FFI` + `#Unsafe` gate, comptime refusal of foreign calls, and `#build.target.layout.*`.
12. **Cutover & deletion list (once external libraries ship):**
    - Delete the 24 hard-coded `impl Language` structs (`Core/Prelude/Prelude.jet:1767-1910`) or shrink to ratified first-party roots (Ballot B2), updating `Compiler/JetFoundation/Source/Registry/LanguageRoots.jet` and `Jetpack/PackageModel/Source/Foreign/Bridge/BinderDescriptor.jet`.
    - Delete or extract per-language CLI/driver hosts: `Compiler/JetCLI/Source/CLI/ForeignBind.jet` (492 LOC), `CHeaderBind.jet` (440 LOC), `RustForeign.jet` (817 LOC), `ImportBindings.jet` (576 LOC), `AuditForeign.jet` (366 LOC), `Bindings.jet` (140 LOC), `Compiler/JetDriver/Source/Driver/RustForeign.jet` (442 LOC), `RustForeignSource.jet` (297 LOC), and language-specific branches of `ForeignProviders.jet` (1,527 LOC), `ForeignDeps.jet` (307 LOC), and `ForeignLink.jet` (854 LOC).
    - Delete `extern rust` grammar from `Compiler/JetParser/Source/Parser/Declarations/Foreign.jet` (lines 69-85) if Rust extracts out of core (Ballot B2).
    - Migrate `Jetpack/PackageModel/Tests/ForeignBinderEffectLeaves.jet` and `Tests/Cases/FFIPython/python_sidecar_binds_runs_and_launders_failure.case` from bare `FFI` to package-scoped `<pkg>.FFI("<lib>")`, and remove the hard-coded `"c.FFI"` alias string in `Core/Target/Target.jet:79,107`.
    - Shrink `Docs/Spec/spec.md` §"Foreign-function interfaces" (`spec.md:6826-`) to the minimal C ABI primitives, `Language` trait, `FFI` effect root, and pointers to external bridge packages.

---

## 9. Owner ballots required

No implementation choice may substitute for these owner decisions:

- **B1 — Constant-time validator home:** (a) **Recommended:** Ratify the live `Compiler/JetTimingCheck/` statically linked, fail-closed compiler component + `Docs/Spec/Reference/constant-time.md` and drop the dynamic `Core/Crypto` compiler-pass plugin requirement. (b) Invent a public compiler-pass IR/emission-log plugin ABI for `Core/Crypto` (accepting I8 new-mechanism cost, ABI freeze, and mandatory core fail-closed enforcement for non-`Core/Crypto` users).
- **B2 — First-party FFI boundary:** (a) Keep minimal C ABI primitives only; extract C header binding (`use m: "<lib>.h"`), Python, Rust (`extern rust`), and all other 21 languages into external `ForeignBridge` libraries. (b) Keep C and Rust first-party; extract Python and the other 21 languages. (c) Keep C first-party; extract Rust, Python, and the rest.
- **B3 — `ForeignBridge` trait, DSL, and driver link/cache-key API:** Public API and build-stage effect policy (`Exec`/`FS` for invoking `cargo`/`cc`/`clang`/`pkg-config` during binding/linking, typed link requests, and bridge-identity cache keys).
- **B4 — Vetted `#Unsafe` gate sealing for non-Core bridges & target effect naming:** How external FFI packages interact with `deny: [Unsafe]` callers (keep `FFI` under `Unsafe` with no third-party seal vs explicit package-trust sealing), and replacing hard-coded `"c.FFI"` in `Core/Target/Target.jet:79,107` with a non-alias-dependent capability/root check.
- **B5 — Python execution mode & fallible foreign close:** (a) Keep the supervised out-of-process worker as the safe default, gating in-process CPython behind `#Unsafe` with `^PyGIL` + owned/borrowed handle typing. (b) In-process by default (requires stating the perf-cell mode and crash-isolation trade-off). Paired ruling: infallible `Close` (`Never!`) + explicit `finish: fn(^^self) -> Unit E!` vs fallible `Close`.

---

## 10. Scope and limits of this audit

- **Read-only verification:** No compiler build, `jet test`, or `jet perf` benchmark was executed in this session. Every finding is grounded in direct reads of `7b38e65d166` source files, registries, and committed `.stderr` UI snapshots.
- **Unmeasured items:** Cold-compile throughput impact of a hypothetical Wasm-hosted constant-time pass plugin (§5.2 G-CT3) and IPC vs in-process Python throughput (§6.2 G-F5) are architectural assessments, not timed runs.
- **LSP rename check for `Migration{ ... }` (§3.2):** Noted as a structural risk because field names inside `Migration` are raw DSL text rather than `KeyPath` holes; live LSP rename behavior was not executed.
