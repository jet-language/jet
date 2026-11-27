# Power Asserts & Structural `assert_eq` Diffs — Design Review

- **Date:** 2026-11-26
- **Scope:** Full mechanism review for power `assert` subexpression alignment and structural `assert_eq` diffs across structs, lists, maps, and text (zero new syntax, zero overhead on the passing path, tier parity across `O0`, `O1`, `O2`, web, and comptime `#run`).

---

## 1. Prior Art & Design Positioning

Jet's design draws on the proven ergonomics of four systems while respecting Jet's ownership model (no hidden copies, single evaluation, zero passing-path cost, zero new syntax):

- **pytest (Python):** Rewrites plain `assert expr` statements at bytecode compile time so ordinary assertions report intermediate values without requiring assertion DSLs (`assertThat`, `expect(...).toEqual(...)`). Jet adopts the same zero-new-syntax principle directly in `JetIR`, without source/AST rewriting or re-evaluation.
- **Groovy / Kotlin power-assert:** Lowers failing assertions into column-aligned subexpression waterfall diagrams rendered directly underneath the source line, using vertical pipes (`|`) sorted by source column so nested subexpressions never collide. Jet adopts this exact waterfall geometry in `jet_rt_assert_diagram`.
- **Rust `pretty_assertions` & `assert2`:** `pretty_assertions` provides unified line diffs for multi-line strings and structured displays on equality failures; `assert2` captures subexpression values inside failing assertions. Unlike proc-macro solutions in Rust, Jet lowers directly from checked `BodyTree` + type layouts in `JetIR`, so `assert_eq` emits true type-driven structural paths (`buyer.age`, `[1]`, `["env"]`) without re-parsing `Debug` text and without requiring a separate crate or macro syntax.

---

## 2. Current State Audit — Every Place `assert`, `assert_eq`, and Test-Diff Rendering Live

Every assertion and test-diff surface in the repository was audited before designing the cutover:

| Layer | File(s) & Symbols | Behavior | Role in Cutover |
| :--- | :--- | :--- | :--- |
| **Prelude / Surface Docs** | `Compiler/Prelude/Core/prelude.jet:17-18`, `Docs/Spec/spec.md`, `Docs/Spec/Reference/core-library.md` | Documents ambient builtins `assert(cond: Bool[, msg: String])` and `assert_eq(a, b)`. | Registered as ambient builtins in all editor grammars (`Tools/Editors/jet.tmGrammar:305`, `Tools/Editors/Vscode/Syntaxes/jet.tmLanguage.json:305`, `Tools/Editors/TreeSitter/grammar.js:23`, `Tools/Editors/Zed/languages/jet/highlights.scm:98`); zero new syntax required. |
| **Type Checker (`JetSema`)** | `Compiler/JetSema/Source/Sema/Calls/Direct.jet`, `Tree.jet`, `BodyFlatten.jet` | Lowers `assert` into `TExprKind.RequireStop{kind: TRequireKind.Require{cond, msg}, location, always_stops}` and `assert_eq` into `TRequireKind.RequireEq{left, right, hook}`. Every subexpression preserves its checked `Type` and source `Span` in `BodyTree`. | Already preserves all type and span facts needed for power asserts and structural diffs. No Sema AST/IR schema change or new syntax required. |
| **IR Lowering (`JetIR`)** | `Compiler/JetIR/Source/BuildAssert.jet`, `BuildExpr.jet`, `BuildTypes.jet` | Captures reached subexpressions of `assert(cond)` with zero formatting on the passing path, renders reached values inside `if !condition` via `ir_render(..., IRRender.Debug)` (supporting custom `impl Debug` hooks via `ir_render_has_debug_impl`, structural fallback under `Debug` in `ir_render_nominal`, and cycle-safe arbitrary nesting depth via `visiting`), and lowers type-driven `#diff<row>` structural diffs inside `if !equal`. | Single IR owner of subexpression capture and structural diff lowering across `O0`, `O1`, `O2`, web, and comptime. |
| **Runtime Stop & Formatting (`JetRuntime`)** | `Compiler/JetRuntime/Source/AssertDiff.jet` (factored into `Assert.jet` on `dev`), `Trap.jet`, `Compiler/JetFoundation/Source/Registry/RuntimeCExports.jet` | `jet_rt_assert_diagram` formats column-aligned waterfalls; `jet_rt_assert_diff_text` formats bounded LCS multi-line diffs and single-line Unicode scalar offsets; `trap_require_stop` prints `detail` gated by `!fault_frames_off()`. | Single runtime owner of stop formatting and assertion text diffs; preserves the 6-word `jet_rt_require_stop` ABI. |
| **IR Evaluator (`JetEval`)** | `Compiler/JetEval/Source/IR/Native.jet:1151-1174` | Handles `X64_COMPTIME_STOP_REQUIRE` for `#run` / compile-time evaluation, surfacing both the power-assert diagram (`c` when `a == 0`) and the structural diff (`b` when `a == 1`). | Brings `#run` / comptime failures to parity with native and web stops while keeping bare `panic` and scalar `assert_eq` unchanged. |
| **Stdlib Testing (`Core/Testing`) & Case Harness (`JetTestKit`)** | `Core/Testing/Testing.jet` (`unified_diff`, `testing_unified_diff`), `Compiler/Prelude/Core.rows`, `Compiler/JetTestKit/Source/Expect.jet` (`kit_expect_unified`) | `Core/Testing/Testing.jet` generalizes and exports one shared bounded LCS `unified_diff` helper in `Compiler/Prelude/Core.rows`; `JetTestKit/Source/Expect.jet` stays `s1`-bootstrappable until the next seed embeds `core.testing.unified_diff`, then switches to a 1-line delegation (`max_body_lines: 37`). | Stage 1 exports `core.testing.unified_diff` without breaking `s1 -> s2`; Stage 2 (post-seed promotion) deletes `Expect.jet`'s loop and wires `Core/Testing/Testing.jet` to `jet_rt_unified_diff`. |

---

## 3. Attacking the Mechanism — Hard Problems & Design Choices

### 3.1 Why Subexpression Capture Must Happen in `JetIR`
1. **No re-evaluation / side-effect duplication:** Evaluating `assert(f() + g() == target)` calls each subexpression **exactly once** in Jet's exact left-to-right short-circuiting order.
2. **Zero formatting overhead on the passing path:** All `ir_render(..., IRRender.Debug, ...)` calls, `StringBuilder` allocations, diagram sorting, and structural diff walks live **strictly inside `if !condition { ... }` / `if !equal { ... }`**.
3. **SSA dominance across `O0`, `O1`, and `O2`:** Unconditional captures reuse existing SSA slots; conditional captures inside short-circuit branches (`&&`, `||`, `??`, `CompareChain`) write into pre-allocated frame cells guarded by 1-word `reached` flags so `ir_ssa_verify` holds across every optimization tier.
4. **Custom render hooks & arbitrary nesting depth:**
   - `ir_render_has_debug_impl` lets `ir_assert_type_renderable` accept any nominal type with a usable `impl Debug` (even if its fields include unrenderable runtime handles such as `mem.Arena`).
   - `ir_render_nominal` only rejects un-dispatched `show`/`display` hooks outside `IRRender.Debug`, so types with `impl Display`/`Printable` and no `impl Debug` fall back cleanly to structural Debug field rendering rather than failing IR lowering.
   - A cycle-safe `visiting: ^[String]` set replaces the earlier ad-hoc `depth > 4` cutoff, so structs nested arbitrarily deep (`> 4` levels) and recursive structs (`Node { next: Node? }`) capture and render cleanly through `#render.debug<row>` helpers.
5. **Move safety & `--backtrace=off` compatibility:** Non-copyable moved subexpressions are excluded from post-failure capture (no hidden copies). Bare literals emit `detail = 0`, `trap_detail` respects `fault_frames_off()`, and `.expect_fail(message:)` keeps raw message matching intact.

### 3.2 Pixel-Exact Source Column Alignment
`trap_context` prints `<line> | <source_line>` (`digits + 3` prefix columns before column 1). `jet_rt_assert_diagram` sorts reached `(col, text)` pairs ascending by 1-based scalar column, deduplicates identical columns in favor of the enclosing post-order expression, emits one `|` connector row, and prints values rightmost-first so no value text collides with a vertical pipe to its right.

### 3.3 Type-Driven Structural Diff for `assert_eq`
`JetIR` lowers `#diff<row>` per nominal type (mirroring `#render` and `#eq`):
- **Structs:** compares fields in declaration order (`field`, `outer.inner`).
- **Lists / fixed lists / views:** compares `0..<min(l, r)` (`[i]`), plus trailing `extra` / `missing` items.
- **Maps (`[K:V]`):** walks ordered keys for `extra`, recursive value diffs (`[k]`), and `missing`.
- **Tuples / Options / Results / Payload Enums:** recurses through payloads when tags match, emits leaf diff when tags differ.
- **Text (`String`):** delegates to `jet_rt_assert_diff_text` (bounded LCS line diff for multi-line strings; first differing Unicode scalar offset with caret for single-line strings).
- **Scalars & Bounds:** top-level plain scalars emit `detail = 0`; leaf differences cap at 32 entries with `... (more differences omitted)`.

### 3.4 Zero-ABI-Breakage Wire Format
`jet_rt_require_stop(kind, descriptor, message, left, right, locals)` keeps its exact 6-word C ABI across native (`O0`/`O1`/`O2`), web (`--target web`), and comptime (`JetEval`):
- `kind == 0` (`assert`): `message` = stop message; `left` = aligned waterfall diagram handle (or `0`); `right` = `0`.
- `kind == 1` (`assert_eq`): `message` = structural diff handle (or `0`); `left` = `Debug(got)`; `right` = `Debug(expected)`.

---

## 4. Exact Cutover List & Deleted Copies

### Files Added / Owned
- `Docs/Audits/2026-11-26-power-asserts-review.md` — this design review.
- `Compiler/JetRuntime/Source/AssertDiff.jet` — single runtime owner of `jet_rt_assert_diagram` and `jet_rt_assert_diff_text`.
- `Compiler/JetIR/Source/BuildAssert.jet` — single IR owner of power-assert subexpression capture and `#diff<row>` structural diff lowering.
- `Compiler/JetIR/Tests/PowerAssert.jet` — IR unit tests verifying zero passing-path formatting, short-circuit SSA dominance, structural diffs, custom `Debug`/`Display` render hooks, deep (`> 4` level) nesting, and recursive struct capture across `O0`, `O1`, and `O2`.
- `Examples/Tooling/PowerAssert/PowerAssert.{jet,out}` — executable golden example for passing and failing `assert` / `assert_eq`.
- `Tests/Cases/JetTest/power_assert_and_structural_diff.case` — end-to-end case test proving `O0`, `O1`, and `O2` parity across structs, lists, maps, and text.
- `Tests/Cases/JetTest/power_assert_web_tier.case` — end-to-end case test proving `--target web` (`node`) parity for failing `assert` waterfalls and `assert_eq` structural diffs.

### Files Modified
- `Compiler/JetIR/Source/BuildTypes.jet` — add `ir_render_has_debug_impl` and allow structural Debug fallback in `ir_render_nominal` when `mode == .Debug`.
- `Compiler/JetIR/Source/BuildAssert.jet` — replace `depth > 4` and `ir_render_hook` skips with cycle-safe `visiting` and `ir_render_has_debug_impl`.
- `Compiler/JetEval/Source/IR/Native.jet` — include power-assert diagrams and structural diffs in `X64_COMPTIME_STOP_REQUIRE` (`#run`) diagnostics.
- `Core/Testing/Testing.jet` & `Compiler/Prelude/Core.rows` — expose single shared `core.testing.unified_diff` helper (Stage 1 of bootstrap-safe diff cutover).
- `Compiler/JetTestKit/Source/Expect.jet` — mark `kit_expect_unified` for Stage-2 post-seed cutover to `core.testing.unified_diff` (keeping `s1 -> s2` compilation green).
- `Compiler/JetFoundation/Source/Registry/RuntimeCExports.jet`, `Compiler/JetRuntime/sources.list`, `Compiler/JetRuntime/Source/Trap.jet`, `Compiler/JetIR/Source/Build.jet`, `Compiler/JetIR/Source/BuildExpr.jet`, `Docs/Spec/spec.md`, `Docs/Spec/Reference/core-library.md`.

### Deleted Copies / Duplication Eliminated
- No duplicate expression evaluator (capture hooks directly into `ir_expr` / `ir_binary_chain`).
- No `Debug` string parser (structural diff lowers directly from `JetIR` type layouts).
- Unified diff consolidation is bootstrap-staged in two clean steps: Stage 1 generalizes and exports `core.testing.unified_diff` in `Core/Testing/Testing.jet` + `Compiler/Prelude/Core.rows`; Stage 2 (immediately after `s2` embeds the updated `Core.rows` and `jet_rt_unified_diff`) deletes the remaining loop in `Compiler/JetTestKit/Source/Expect.jet` (`kit_expect_unified` -> `testing.unified_diff(..., max_body_lines: 37)`) and wires `Core/Testing/Testing.jet` to `jet_rt_unified_diff`.

---

## 5. Residual Gaps & Follow-Up Card Rows

1. **Stage-2 diff cutover (post-seed promotion):** Once the promoted seed embeds both `core.testing.unified_diff` (from `Compiler/Prelude/Core.rows`) and `jet_rt_unified_diff` (from `JetRuntime`), replace `Compiler/JetTestKit/Source/Expect.jet`'s `kit_expect_unified` loop with `testing.unified_diff("expected/{path}", "actual", expected, actual, max_body_lines: 37)` and wire `Core/Testing/Testing.jet`'s `unified_diff` to `jet_rt_unified_diff`.
2. **Multi-line `assert(...)` conditions:** Subexpressions on lines other than `report.source_line` fall outside the single-line source snippet and are currently omitted from the waterfall (the top-level stop and `locals:` still print).
3. **Moved non-copyable temporaries inside `assert(...)`:** A non-copyable value moved into a consuming call inside the condition is intentionally omitted from post-failure capture to preserve zero hidden copies on the passing path.
4. **Opaque foreign/host handles and closures:** Values without structural fields or a `Debug` implementation fall back cleanly to `expected: ..., got: ...` without fabricating paths.
5. **Large collection / text diff caps:** Structural diffs cap at 32 leaf entries and multi-line text LCS diffs cap at 256 lines to bound failure latency and memory usage.
6. **Direct runtime C/Jet unit test for `AssertDiff`:** Add a dedicated runtime-level test exercising `jet_rt_assert_diagram` column deduplication/truncation edge cases and `jet_rt_assert_diff_text` multi-byte UTF-8 boundary handling directly against the runtime export.
