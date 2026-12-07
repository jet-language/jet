# Design review: one lane type (card #4167, D-LANES1=A)

Date: 2026-12-05.

This review gates the build commits of the Lanes cutover (AGENTS.md, "Design review before build").

- **Cite checks.** Every cite was checked against the current tree.
- **Prototype run.** It used the a0.0.46-dev compiler; see "Prototype proof".
- **Defect probes.** Re-run today with `jet check` on the b25 compiler.

## Claim

One Core type replaces the 20 named lane types:

```
Lanes: struct<T: Numeric, N: Int> { lanes: [T#N] }
```

- **The 20 names it replaces:**
  - F32x4, F32x8, F64x2, F64x4
  - I8x16, U8x16, I16x8, U16x8, I32x4, U32x4, I64x2, U64x2
  - I8x32, U8x32, I16x16, U16x16, I32x8, U32x8, I64x4, U64x4
- **Native width.** `Lanes<T>`, with no `N`, is the target's native width.
- **Reduction order.** Reductions fold left to right in lane order, so every tier produces the same bits.
- **Generic code.** Generic code over "the widest native width" can be written. So can a vector-length-agnostic spelling for Arm SVE and RISC-V V.

## Strongest existing solutions

| System | How it spells a lane vector |
|---|---|
| Mojo | `SIMD[dtype, size]`: one parametric struct; a scalar is `SIMD[_, 1]` (Modular `std/simd.mojo`) |
| Rust | `core::simd::Simd<T, N>`, with `LaneCount<N>: SupportedLaneCount` bounding the width |
| Highway | `ScalableTag<T>`: the width is chosen per target at compile time |
| Arm SVE ACLE | `svfloat32_t`: a sizeless type whose lane count is known only at run time |
| Zig | `@Vector(n, T)` |

Each is one parameterised type, not a named family, which supports the claim.

## Prototype proof

A user-level copy, `LaneX<T: Numeric, N: Int>`, ran on O0, O1, O2, AOT and web. The output was byte-identical for `F32×4` and `I32×8`.

It covered:
- `from_array`, `count` (returns `N`) and `lane`;
- `sum` and `product`, folding left from lane 0, and `min`;
- `shuffle(order: [Int#N])`;
- `impl Add`, `impl Sub` and scalar `impl Mul(T)`;
- a generic kernel `sum_sq<N: Int>` at N=4 and N=2.

So arithmetic, reductions and shuffle need no compiler change.

## Attacks

Each attack is a gap. It becomes a criterion on #4167, or a ballot where noted.

### 1. Splat

`[T#N].filled(value)` refuses a number-parameter `N`.

- **Probe (b25).** `Fill: struct<N: Int>{ … [Int#N].filled(value) … }` reports `Jet.UnknownMethod: \`[Int#N].filled\` needs a known length`.
- **Where.** `sema_expr_check_list_type_static` (`Compiler/JetSema/Source/Sema/Expressions/CollectionHeads.jet:62-83`) expands `filled` into a literal at sema time. It goes through `sema_loop_fixed_length`, which reads `measure_literal_value` (`Compiler/JetSema/Source/Sema/LoopFacts.jet:199-205`).
- **Fix shape.** Lower a per-instance fill in IR as a new `TBuiltinOp`. The exhaustive matches in BodyCodec, CostFacts, BuildRoutes, RouteBuiltin and BuildPriorityQueues must take the new op.
- **Verdict.** Holds as a gap. **Criterion:** "`Lanes<T, N>.splat(v)` works for a number-parameter `N` on every tier".

### 2. Literal count for a symbolic length (type hole)

Inside a declaration with a number parameter `N`, `[T#N]{}` and `[T#N]{v}` pass sema for every `N`.

- **Probe (b25).** `Gen: struct<N: Int>{ lanes: [Int#N], empty: fn() -> Gen<N> { Gen<N>{lanes: [Int#N]{}} } }` checks clean.
- **Earlier run.** It printed `0` for `Gen<4>`, then stopped with `Jet.ArithmeticOrBoundsFailure` on `g.lanes[3]`.
- **Cause.** The count check (`Compiler/JetSema/Source/Sema/Expressions/Literals.jet:752`) runs only when `measure_literal_value(len)` is a literal. A `Measure.Symbol` length skips it.
- **Fix shape.** When the length is a number parameter of the enclosing declaration, a list literal can never be proven to have `N` items, so refuse it with E0963 and a message of its own. This needs a UI snapshot.
- **Verdict.** A soundness defect.
  - **Criterion:** "a `[T#N]` literal with a number-parameter `N` is refused".
  - Splat (attack 1) is then the only way to fill such a list.

### 3. Identity element in generic methods

`T.zero()` inside a method of `S<T: Numeric>` fails with `Jet.UnknownName: Nothing named \`T\` exists here`.

- **Probe (b25).** `Acc: struct<T: Numeric>{ … total: fn(self) -> T { ^sum: T.zero() … } }` reports the error above.
- The same call works on a function-level `fn<T: Numeric>`; see `Examples/Metaprogramming/Generics/TypeFunctions/StaticSelf.jet`.

**Reduction identity and −0.0.** The named family starts `sum` from `0.0`. A generic fold from lane 0 gives `-0.0` when every lane is `-0.0`, where today's result is `0.0`.

- **Options.**
  - Pick one rule: the `T.zero()` start once this defect is fixed, or the lane-0 fold.
  - Re-bless `core_math_values_render.out` and the SimdWitness goldens, stating that reason.
- **Verdict.** Holds as a gap. **Criterion:** "`T.zero()` resolves in methods of a generic struct; Lanes reductions use one stated identity rule".

### 4. Scalar on the left (`2.0 * v`) — owner gate

Today this has 72 concrete scalar-left impls in `Core/Math/Math.jet`, for example `impl F32.Mul(F32x4)`.

- **The problem.** Impl parameters bind only on the implementing type, so `impl F32.Mul(Lanes<F32, N>)` with a free `N` has no spelling.
- **Existing special case.** Sema special-cases scalar `Mul`/`Div` on lanes (`Compiler/JetSema/Source/Sema/Expressions/DomainOperators.jet:293-299`).
- **Options.**
  - (a) Add a generic trait-argument impl parameter. This is new surface.
  - (b) Drop scalar-left and keep only `v * s`. This changes the surface.
  - (c) Keep a compiler rule. That is a name-keyed special case, against the one-source-of-truth rule.
- **Verdict.** Needs an **owner ballot**.

### 5. Native width `Lanes<T>`

This needs a default for a struct's number parameter, resolved per target.

- **Inputs.**
  - The runtime already reports the width (`jet_compute_simd_lanes`, `Compiler/JetRuntime/Source/HostParallelism.jet:559`).
  - A possible sema hook is `sema_type_resolve_declared_rows` (`Compiler/JetSema/Source/Sema/TypeRelations.jet:2258`).
- **On web.** The native width is the wasm-simd128 width. Outputs match across targets only because reductions have a fixed order.
- **Verdict.** The spelling is ratified (D-LANES1=A), but the default mechanism is new language machinery. **Criterion:** "`Lanes<T>` resolves to the target's native width, and one generic kernel prints the same output on native and web".

### 6. Chunk loops and the "no storage" rule

`xs.lanes()` and `xs.lanes<N>()` chunk loops, with a masked tail, plus `reduce_unordered`, are part of the D-LANES1=A surface. None of them is built.

`Lanes<T>` may not be stored in a struct. That rule needs:
- a sema rule;
- a diagnostic row;
- a UI snapshot;
- an example.

**Verdict.** Gap. Each item becomes a **criterion**.

### 7. Swizzles

`__swizzle2/3/4` and `__swizzle_set*` are declaration-driven hooks (`Compiler/JetSema/Source/Sema/Expressions/Places.jet`, around line 1737).

- They stay keyed on the mechanism, but must work on `Lanes<F32, 4>` and `Lanes<Float, 2>`.
- `Compiler/JetIR/Source/CompilerOwned.jet:344-345` names the `x, y, z, w` fields by type name (`"F32x4"`, `"F64x2"`). It must key on `Apply("Lanes", [F32|Float, 4|2])` instead.

**Verdict.** Mechanical. It is part of the cutover list below.

### 8. Performance

`Tools/Gauntlet/Entries/Nbody/JetExpert/run.jet` is a gauntlet cell with 49 uses of `F64x4`.

**Verdict. Criterion:** a before/after `jet perf` of that cell shows no regression.

### 9. Int, Float and Bool in Core (rest of c3)

- **Already declared in Core.** The fixed-width ints and floats come from `Core/Prelude/Prelude.jet` (`Signed`/`Unsigned`/`IEEE` over `builtin.Word`/`FloatWord`).
- **Still hard-coded.** `foundation_named_type` (`Compiler/JetFoundation/Source/Types/Types.jet:52`) hard-codes Int, Float, Bool, String, Char and Never.
- **What is needed.** Int (an arbitrary-precision word with an inline fast path) and Bool need declarations of the same shape.

**Verdict.** A separate design section. **Criterion** (c3's remainder): it gets its own review before its build.

## Binding cutover list

Counts are `git grep -c` hits on the 20 names. The card cannot close while any row remains.

**Core**
- `Core/Math/Math.jet` (647 hits, lines 8576–12042):
  - delete the 20 structs and the 72 scalar-left impls, and add `Lanes`;
  - port the lane `#Test`s at lines 8738, 8750, 8774, 8784 and 12031.

**Compiler: name-keyed special cases** (each must key on `Lanes`, or be deleted)
- `Compiler/JetFoundation/Data/Syntax/MathLayout.jet:21-33`
- `Compiler/JetFoundation/Source/Types/Types.jet:2443-2447`
- `Compiler/JetSema/Source/Sema/Calls/MathLanes.jet:25-26`
- `Compiler/JetSema/Source/Sema/Expressions/DomainOperators.jet:255-261, 299`
- `Compiler/JetSema/Source/Sema/Expressions/FixedArithmetic.jet:12, 105, 355-356`
- `Compiler/JetSema/Source/Sema/Expressions/Places.jet:1736` (comment and swizzle shape)
- `Compiler/JetSema/Source/Sema/CoreUsage.jet:763`
- `Compiler/JetIR/Source/BuildHelpers.jet:69`
- `Compiler/JetIR/Source/CompilerOwned.jet:344-345`

**Rows**
- `Compiler/Prelude/Core.rows:204-205`
- `Compiler/Prelude/CoreUnits.rows:112`
- `Compiler/Prelude/Intrinsics.rows:108`

**Tools**
- `Tools/Agent/core-coverage-ratchet.json` (314 hits): regenerate it; never raise a ceiling.
- `Tools/Agent/core-coverage-routes.tsv` (34 hits)
- `Tools/Gauntlet/Entries/Nbody/JetExpert/run.jet` (49) and `entry.json` (3)

**Examples** (each with its `.out`)
- `Examples/LowLevel/{LaneScalarBroadcast, IntegerLaneBits, LinalgSIMD, Swizzle, NumericSwizzle, SIMDWide}`
- a new golden for a generic-width kernel

**Tests**
- `Tests/Cases/SimdWitness/*`: 5 fixtures, 5 cases.
- `Tests/Cases/ComptimeCorePureParity/*`: 6 inputs.
- `Tests/Cases/CoreLib/{core_math_values_render.case, core_math_values_render.out, Fixtures/CoreMathValuesRender/fixture.jet}`
- `Tests/Run/DataMathReactive/SimdLanesOpsAndReductions.jet`
- `Tests/Run/UnsafeAndRuntime/{LinalgDispatch, LinalgSourceIdentity, VectorResultValues}.jet`
- `Tests/Fuzz/Sema/Valid/ex_lowlevel_linalg_simd.jet`

**UI snapshots** to regenerate on the batch compiler:
- `Tests/UI/{math_operator_mismatch, lane_scalar_wrong_element_type, swizzle_numeric_invalid, simd_reduce_bad_marker, float_lane_shift}`

**Spec**
- `Docs/Spec/spec.md:1977-1982`
- `Docs/Spec/Reference/syntax-surface.jet:767`

## Verdict

A single generic lane type works on every tier with no compiler change for arithmetic, reductions and shuffle. It cannot ship yet:

1. Splat needs attack 1 fixed, and soundness needs attack 2 fixed.
2. Scalar-left broadcast needs the owner's choice (attack 4).
3. Native width needs a default mechanism for number parameters (attack 5).
4. The named family must be removed in the same batch as `Lanes` lands, because the tree is greenfield and has no alias stage.

The NEON half of c2 needs an AArch64 backend (#6418) and is held by the cross-platform freeze, so it goes to a ballot with attack 4.
