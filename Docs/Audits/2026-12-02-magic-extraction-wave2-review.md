# Design Review: Compiler Magic Extraction Wave 2 (Domain Frameworks → `Core/`)

- **Date:** 2026-12-02
- **Scope:** Extract hardcoded domain frameworks (`Serde`/`Codable`/`Patchable`, `SQL`/`DB`, `HTTP`/`Web`/`App`, `Grammar`, `Jobs`/`Frames`/`Compute`/`Game`) out of `Compiler/` into cohesive `Core/` library modules over minimal general compiler seams.
- **Verdict:** **PROCEED IN 5 SUB-WAVES (`2A`–`2E`) WITH EXPLICIT SCOPE BOUNDARIES AND 4 OWNER BALLOTS.** Dedicated compiler code is **20,443 LOC** primary (**24,870 LOC** incl. coupled CLI/Driver/Foundation/Runtime files) — not `~16,000 LOC`. Two items (`WebPartition.jet` JS/Wasm backend partitioning and `KeyBy.jet` core trait-law checking) **must stay in `Compiler/`** rather than being forced into library code, and call-site AST scrapers (`DataFilterSQL`, `DBPolicySQL`, `Live`, `AppJobs`, `ComputeModels` `wrt:`, `Scheduling/Frames`) require an owner ruling between a general `#Quote` seam vs zero-magic library APIs.

---

## 1. Strongest Existing Solutions (Primary Sources)

1. **Rust `serde_derive` + `sqlx` + `axum` + `pest`**: Domain frameworks are 100% libraries outside `rustc`. *Strength:* zero compiler bloat. *Weakness Jet avoids:* compile-time macro expansion overhead when every type derives `Serialize`/`Deserialize` eagerly, and untyped proc-macro error messages; Jet solves this with lazy demand-driven derive templates (**S1**) and typed `TypeInfo` reflection.
2. **F# Quotations (`<@ expr @>`) & C# `Expression<Func<T, bool>>` (LINQ / EF Core)**: Typed compile-time expression trees passed to library query translators (`Where`, `Join`, `GroupBy`) so SQL pushdown lives 100% in the database library without hardcoding SQL in the compiler.
3. **Swift Macros + Result Builders (`SE-0389`, `SE-0289`) & Scala 3 `inline`/Staging (`quoted`)**: Comptime item-expanding declarations and typed AST quotation with hygienic module references, avoiding hidden `import` injection.
4. **Odin / Jai `#run` + Compiler Message Loop**: Compile-time read-only inspection of settled program declarations, call graphs, and attributes (`#On(compiler.settled)`) to run domain-specific static checks (N+1 queries, auth boundaries, purity) without modifying the compiler binary.

---

## 2. Adversarial Attack on Every Domain

| Domain | Live Compiler LOC | Verdict | Exact Architectural Reality & Risks |
|---|---:|---|---|
| **Grammar DSL** (`Grammar{Items,Parse,Walk,Print}.jet` + `Pipeline.jet` `GrammarBatch`) | 2,745 Sema + 230 Driver | **EXTRACT (2A)** | DFA/lookahead/table planning ALREADY lives in `Core/Grammar/`. Only the AST emitter and two-phase `GrammarBatch` driver loop remain in `Compiler/`. Also depends on ~30 `sema_serde_items_*` helpers — extract BEFORE Serde! Needs general comptime item expansion + hygienic package paths (**S2**). |
| **`Patchable.jet`** | 141 Sema | **EXTRACT (2A)** | Already a pure string-templated generator emitting `T.Patch` + `apply`/`diff`/`merge`. Trivial migration onto Wave 1 templates once nested type names (`#{name}.Patch`) are supported. |
| **Serde / Codable** (`SerdeItems.jet`, `Serde.jet`, `CodableOptions.jet`) | 4,069 Sema+Found | **EXTRACT (2B)** | **Compile-time trap:** naive eager derive on every struct/enum will regress cold compile throughput (30M LOC/s target). Requires **S1** (`lazy: true` demand-driven body expansion + `auto_derive: true` structural fixed point + full field marker/rename reflection). |
| **`KeyBy.jet`** | 676 Sema | **KEEP IN COMPILER** | **Misclassified:** `KeyBy` enforces core equality/ordering/hash identity laws (`==`, `<`, `Map`, `Set`, inter-type key cycles `E0502`, conflict with manual `Equatable`/`Comparable` `E0908`) coupled to `Comparability.jet`. Belongs in core trait checking unless generalized into `Traits.jet` trait-law metadata. |
| **Jobs / Kernel / ComputeValidation / Game** (`Jobs.jet`, `Kernel.jet`, `ComputeValidation.jet`, `Calls/Game.jet`, `Scheduling/Frames*.jet`, `CLI/Jobs.jet`, `ComputeModels.jet`) | 3,556 Sema + 181 CLI | **EXTRACT (2C)** | `#Job` custom parser (`DeclarationMarkers.jet:681-920`) is obsolete legacy predating `MarkerRules.jet`. `Kernel.jet` (251 LOC) is NOT GPU codegen — only a purity verifier with a hardcoded 29-entry allowlist `SEMA_KERNEL_SAFE_COMPUTE_CALLS` -> replace with `#KernelSafe` marker + **S3**. `ComputeValidation.jet` -> **S3**. `Calls/Game.jet` vanishes once `Core/Game` owns real structs (coordinate `BuildGame.jet` deletion with Wave 3). `ComputeModels` `wrt:` and `Scheduling/Frames` `on_frame` need **S4** or ballot. |
| **SQL / DB / Data Query** (`DBPolicySQL.jet`, `DataFilterSQL.jet`, `SQLRowLoop.jet`) | 2,599 Sema+Driver | **EXTRACT (2D)** | Wave 1 covers **0%** of these. `SQLRowLoop.jet`'s `E2712` in `JetDriver` is a pre-existing I3 violation -> move to typed `SQL<Kind>` in `Core/DB/SQL.jet` + `L0308` on **S3**. `DataFilterSQL` & `DBPolicySQL` perform call-site lambda/fn-body AST pushdown to SQL -> require **S4** (`#Quote`/`ExprInfo`) or ratified library query APIs (owner ballot). |
| **HTTP / Web / App** (`HTTPMount.jet`, `AppRoutes.jet`, `Live.jet`, `AppJobs.jet`, `AppCaller.jet`, `Methods.jet:1804-2137`, `AppSource.jet`, `CLI/WebGraph.jet`, `WebPartition.jet`) | 6,657 Sema+Found + 2,519 CLI/Methods | **SPLIT & EXTRACT (2E)** | **Attack on `WebPartition.jet`:** JS vs Wasm backend codegen bucketing (`FnBody.web_bucket`, `E-WEB-ABI-TYPE`, `E-WEB-TARGET-BROWSER`, `E-WEB-CROSS-PARTITION`) is core multi-target compiler lowering consumed by `Compiler/JetWeb/` — **MUST STAY IN COMPILER**. Extract only app-boundary placement (`E2823`/`E2824`) via **S3**. `HTTPMount` (3,419 LOC) splits into declaration-site mount derive (**S1**) + route check + unmounted warnings (**S3**). `AppCaller` (`E2815`) -> **S3**. `CLI/WebGraph.jet` (2,185 LOC) -> generic comptime JSON graph artifact. `AppRoutes`/`Live`/`AppJobs` -> generated `S.Remote`/`S.Jobs` derives or **S4**. |

---

## 3. Minimal Orthogonal Compiler Seams (I8 — 4 Seams Replace ~20k LOC)

1. **Seam S1 — Lazy & Structural Auto-Derive Templates:** `lazy: true` (header-only stubs at registration, body expanded on demand) + `auto_derive: true` structural fixed point + nested type emission (`#{name}.Patch`) + full marker/rename field reflection.
2. **Seam S2 — Comptime Item-Expanding Declarations + Hygienic Module Paths:** Generalizes `JetDriverStagesPass.GrammarBatch` into `impl T.ExpandItems` (or `#Grammar`) with hygienic package-qualified references (eliminating hidden `ImportDecl` injection).
3. **Seam S3 — `#On(compiler.settled)` Checked-Program Query Seam:** Completes `Prelude/Markers.jet:139,759` with read-only comptime access to settled `FunctionInfo` (call graph, effect rows, loop nesting, `#Recorded` call sites, markers) + `E*`/`L*` diagnostic emission. Eliminates 6 separate compiler passes (`SQLRowLoop` L0308, `AppCaller` E2815, `HTTPMount` unmounted warnings, `Jobs` validation, `Kernel` verifier, `ComputeValidation` purity, `WebPartition` app placement).
4. **Seam S4 — Call-Site Typed Expression Quotation (`#Quote` / `ExprInfo`) — OR Ratified Library APIs (Owner Ballot):** Decides how `DataFilterSQL`, `DBPolicySQL`, `Live`, `AppJobs`, `ComputeModels` `wrt:`, and `Scheduling/Frames` inspect or avoid inspecting call-site ASTs.

---

## 4. Owner Ballots Required Before Building (`D-MAGIC-W2-SEAMS1`)

1. **Scope boundaries:** Confirm keeping `WebPartition.jet` JS/Wasm backend bucketing and `KeyBy.jet` core trait-law checking in `Compiler/`, and assign `BuildGame.jet` + `JetRuntime/Game.jet` cleanly to Wave 2C (deleting them from Wave 3's scope).
2. **Call-site AST scrapers:** Choose **Seam S4** (general `#Quote` / `ExprInfo`) vs zero-magic library APIs (generated `S.Remote`/`S.Jobs`, typed column refs).
3. **Grammar declaration syntax:** Choose **Seam S2** keeping `Name: Grammar{...}` unchanged vs requiring explicit `#Grammar`.
4. **SQL statement classes & purge safety (`E2712`):** Confirm moving `E2712` out of `JetDriver` into `Core/DB/SQL.jet` typed SQL classes (`SQLQuery`/`SQLMutation`/`SQLSchema`) + comptime missing-`WHERE` check.

---

## 5. Sub-Wave Plan (`2A` → `2E`) & Binding Cutover List

- **2A:** `Patchable.jet` + `Grammar{Items,Parse,Walk,Print}.jet` + `GrammarBatch` → `Core/Grammar/` + **S2** (~3,100 LOC deleted; breaks `Grammar` → `SerdeItems` dependency).
- **2B:** **S1** + `SerdeItems.jet`, `Serde.jet`, `CodableOptions.jet` → `Core/Encoding/Codable.jet` (~4,070 LOC deleted; measure cold compile speed before/after).
- **2C:** **S3** + `Jobs.jet`, `DeclarationMarkers.jet` (`PARSER_JOB_PARAMETERS`), `CLI/Jobs.jet`, `Kernel.jet`, `ComputeValidation.jet`, `Calls/Game.jet`, `Scheduling/Frames*.jet`, `ComputeModels.jet` → `Core/{Jobs,Compute,Game}/` (~3,350 LOC deleted).
- **2D:** `SQLRowLoop.jet`, `DataFilterSQL.jet`, `DBPolicySQL.jet` → `Core/{DB,Data}/` via **S3** + **S4**/ballot (~2,600 LOC deleted; fixes `JetDriver` I3 violation).
- **2E:** `HTTPMount.jet`, `AppRoutes.jet`, `Live.jet`, `AppJobs.jet`, `AppCaller.jet`, `Methods.jet:1804-2137`, `AppSource.jet`, `CLI/WebGraph.jet`, and app-boundary placement out of `WebPartition.jet` → `Core/{HTTP,App}/` (~8,400 LOC deleted).

### Binding Cutover Gates (Every Sub-Wave)
- Grep gate: zero references in `Compiler/` to deleted `sema_serde_items_*`, `sema_patchable_*`, `sema_db_policy_*`, `sema_data_filter_*`, `jet_driver_sql_row_loop*`, `sema_http_*`, `sema_app_*`, `sema_grammar_*`, `sema_job_*`, `sema_kernel_*`, `sema_game_*`, `sema_frame_*`, `SEMA_KERNEL_SAFE_COMPUTE_CALLS`, `PARSER_JOB_PARAMETERS`, `GrammarBatch`, `SEMA_GRAMMAR_HEAD`.
- Marker cutover: move `Codable`, `Patchable`, `SQL`, `HTML`, `Job`, `Kernel` out of `Compiler/Prelude/Markers.jet` using Wave 1's Prelude re-export seam; regenerate `PreludeRows.jet`, `SyntaxDictionaryData.jet`, `Core.rows`.
- Full diagnostic & snapshot parity across all 171+ UI snapshots, all domain goldens & cases (O0/O1/O2/comptime/web), repo-wide `jet check --keep-going`, and `jet test Compiler --profile guards`.
- Cold compile throughput check on Sub-Wave 2B (no regression vs `SerdeItems.jet`).
