# Named tensor dimensions: adversarial design review (second pass)

Date: 2026-12-14. Card: Tower #7024 (P29, G3, phase planning).

Evidence base:

- Source: dev at `743ace5c7a08` ("dev: Batch-21", 2026-12-14 04:41).
- Probe compiler: a dev Batch-21 build (`a0.0.47-dev`).
- Probes: every probe ran as `jet run -` on a stdin heredoc, so the repo gained
  no files.
- Tower: read-only reads only (`card show`, `why show`, `decision list`).

This review supersedes `Docs/Audits/2026-12-05-named-tensor-dimensions-review.md`
(the "prior review"). That review issued a "Conditional pass". Section 1.3
withdraws that verdict. Its proposed rows r5/r6 and ballots B1–B4 never reached
Tower: the card still has its four 2026-11-25 criteria and no decisions.

**Verdict in one line:** P29 is not a tweak.

- The static substrate it would extend is broken today. Every shaped parameter
  is an internal compiler error. The producers erase shapes. Inference ignores
  shape names. Erased tensors enter shaped slots unchecked.
- The flagship example `[batch, 784]` needs a *run-time* named axis that no
  ratified mechanism can express.
- Build only after Stage 0 (substrate repair) and owner ballots B1–B6. Section 5
  gives the binding plan.

---

## 1. Grounded current state

### 1.1 Probe evidence (b21 compiler, `jet run -`)

|#|Program fragment|Result (exact)|Meaning|
|---|---|---|---|
|P1|The fixture `Tests/Cases/ComputeParity/…keep_shape_facts_on_the_tensor_substrate` (`Vec<3>`, `Matrix<2, 3>` params)|`Internal compiler error … ir.build unlowered: run …: argument type Matrix<Int, Int>` (likewise `Vec<Int>`)|**I2 violation**: checked code is rejected by IR. Any shaped parameter, even a *correct* one, cannot compile on any tier.|
|P1b|`take: fn(value: compute.Tensor<F32>)`|ICE `argument type Tensor<F32>`|An applied Tensor head has no IR row either.|
|P2|`m: compute.matrix(2, 784, 1.0) !! …`; then `m * m`|the binding is typed `Tensor`; `Jet.MissingOperatorHook: No `*` operator is defined for `Tensor``|The static-fact producer path (ComputeModels alias typing) does not reach bindings. E2512 cannot fire from real values.|
|P3|`compute.zeros([5, 7])` or `compute.matrix(5, 4)` passed to `Matrix<3, 4>`|accepted by sema, then the P1 ICE|An erased value enters a shaped slot unchecked (prior A1 confirmed). A wrong shape is silent until the ICE.|
|P4|`fn(value: Matrix<batch, 784>)` with `batch` undeclared|accepted. Passing a matrix: `Jet.ValueTypeMismatch: `take` wants `Matrix<batch, 784>` for argument 1, but this is `Tensor``|Free shape names are never resolved. The only error comes from P2's erasure, and it names the whole type, not an axis.|
|P5|`Tensor<[batch, 784]>`|`Jet.InvalidStatement: Expected `]` after the list element type, found `,``|The card's title spelling does not parse. `[…]` in type position is the list type.|
|P6|`fn<k: Int>(left: Matrix<2, k>, right: Matrix<k, 3>) { left * right }`|`Jet.OperatorTypeMismatch: `*` can't compare or combine `Matrix<2, k>` and `Matrix<k, 3>``|The product rule is literal-only. A symbolic inner axis is rejected rather than equated.|
|P7|`compute.rank(x)` with `x: Matrix<batch, 784>`|`Jet.ValueTypeMismatch: `rank` wants `Tensor` … but this is `Matrix<batch, 784>``|A symbolic shape falls out of the Tensor family. Shaped→erased widening fails once any axis is a name.|
|P8|`count: fn<N: Int>(xs: [Float#N])`, called `count(a)`|`Jet.UninferableTypeArgument: Can't figure out what `N` should be here`. Explicit `count<3>(a)` works. `count<4>(a)` reports `wants [Float#4] … but this is [Float#3]`.|Number parameters are not inferred from fixed lengths.|
|P8b|`Packet: struct<N: Int>{…}`; `size: fn<N: Int>(p: Packet<N>)`; `size(p)`|prints `4`|Inference **does** bind a number parameter through an ordinary `Apply` argument. This is the mechanism to reuse.|

### 1.2 Where the fact lives today (every copy)

|#|Fact|Location (`743ace5c7a08`)|State|
|---|---|---|---|
|F1|Tensor storage record (`shape: [Int]`, `data: [Float]`, device, numeric_profile, …, all `core_only`)|`Compiler/JetFoundation/Source/Registry/CoreRecordRows.jet:1108-1115,1193`; the field list is copied again at `Compiler/JetIR/Source/CompilerOwned.jet:73`|Two copies of one row.|
|F2|Run-time shape checks|`Core/Compute/Compute.jet` `Err(ComputeError.Shape)` at 174, 186, 342, 357 (and via `broadcast_shape`, matmul); `Core/Compute/Solve.jet:122,160-163,180,195-203`|Correct and once-per-op, but the payload is fieldless.|
|F3|Failure carrier|`Compute.jet:35-104` `ComputeError` (fieldless enum; Display "Incompatible tensor shape.", Debug "compute error: shape mismatch"). Line 34 says a native provider reports a failure *by its position*. `Examples/Math/Compute/ComputeErrorDetail.jet:16` matches `err == .Shape`.|Cannot name an axis. Adding a payload changes a positional native contract and every `== .Shape` test.|
|F4|Static measure representation|`Compiler/JetFoundation/Source/Types/Types.jet:252-334` (`Measure` = Literal, SignedLiteral, Symbol, Combined; `measure_key`)|Sound base. The `kind` string separates "shape" from "length".|
|F5|Rank table "Vec→1, Matrix→2" (three copies)|`Types.jet:2369-2387` (`compute_shape_measures_apply`), `Types.jet:2416-2454` (`is_compute_tensor_application`, `is_compute_shape_type`), `TypeIDOps.jet:268-321`|Literal-only family test (`Types.jet:2424`, `TypeIDOps.jet:313`) excludes symbolic shapes. That exclusion is the root of P7.|
|F6|Head-name tests `"Vec" \|\| "Matrix"`|Parser `Compiler/JetParser/Source/Parser/Types.jet:1052,1144`; `Types.jet:2620` (knowledge); `CoreUsage.jet:304,310,411,417,811`; `TypeRelations.jet:1866-1881` (`SEMA_TYPE_COMPILER_CARRIERS`); `Binary.jet:61,428`|**Nine** places decide what a shaped head is.|
|F7|Printers|`Types.jet:1579-1590`, `TypeIDOps.jet:449-452,526-529`|Literal shapes only; symbolic shapes print the generic form.|
|F8|Parse|`Parser/Types.jet:1046-1079` (`parser_parse_applied_type`), `1085-1091` (an int type argument is a `"length"` Measure), `1093-1137` (`parser_parse_measure`: int, ident, `(a + b)`, `(a * b)`)|Shape and length are two kinds of one concept.|
|F9|Erased↔shaped relation|`Compiler/JetSema/Source/Sema/TypeRelations.jet:1142-1154` (`sema_type_compute_tensor_compatible`, `sema_type_is_erased_tensor`)|Unchecked **both** ways (P3).|
|F10|Name resolution of measures|`TypeRelations.jet:2168-2220` (E0963 only for `.FixedList`; `.Measure` args are walked and ignored); `2648-2723` (`sema_type_resolve_measure` folds module constants)|Free shape names pass (P4).|
|F11|Inference|`Compiler/JetSema/Source/Sema/Inference/Substitution.jet:189-203,267-272,327-330` bind `Measure.Symbol` only inside `.FixedList`; `.Measure(_)` under `.Apply` returns false/unchanged at `281` and `340`|Shape symbols never bind (P6). The prior review's A10 is wrong.|
|F12|Static producers|`Compiler/JetSema/Source/Sema/Calls/ComputeModels.jet:183-266` (literal args of `vec`/`matrix` → `Vec<n>`/`Matrix<r, c>`), called from `Calls/Direct.jet:1410`|Present but ineffective (P2).|
|F13|Product rule (twice)|`Compiler/JetSema/Source/Sema/Expressions/Binary.jet:57-70` (type) and `425-440` (inline `sema_error("E2512", …)` with interpolated ints); `Statements/Returns.jet:159`|A compiler special case. It conflicts with philosophy pillar 5 ("no private compiler hooks").|
|F14|Diagnostic|`Compiler/Prelude/Diagnostics.jet:20864-20890` `MatrixShapeMismatch` (E2512, `.Soundness`, four `String` fields)|Product-only. The inline emitter at F13 bypasses the row's message builder.|
|F15|Compiler-generated names|`CoreUsage.jet:303-313,411-419` register `Vec`/`Matrix` as compiler-made names of `core.compute`; no Core source declares them (`Core/Compute/Compute.jet` has no `Vec<` or `Matrix<`)|Against pillar 5: Core cannot express its own shaped types.|
|F16|IR|`Compiler/JetIR/Source/BuildExpr.jet:5423,5439` fail with "argument type …" when `ir_value_type` has no row; JetIR never calls `is_compute_tensor_family`|The P1 ICE. No erasure point exists.|
|F17|Number parameters|`Compiler/JetFoundation/Data/Syntax/Spellings.jet:41-42` (`<N: Int>`, computed alias); `Compiler/JetSema/Source/Sema/Casing.jet:285-294` exempts number params from casing|Ratified as **build-time** values (D-META-SPELL1, D-MODULE-COMPTIME-PARAM1).|
|F18|Docs|`Docs/Spec/spec.md` (6524 lines) has no Tensor or shape section. `Docs/Spec/Reference/core-library.md:1334-1405` lists `core.compute` with erased `Tensor` only. `Compiler/JetFoundation/Data/Syntax/MathLayout.jet:35-41` says Vec2/Vec3/Mat2… are aliases over `Vec<N>`/`Matrix<M,N>`, but `Core/Math/Math.jet:6494,7058,7205` declare `Vec3`, `Mat3` and `Mat4` as separate structs.|The spec is missing and one doc comment is false.|
|F19|Tests|`Tests/Cases/ComputeParity/compute_fixed_vec_and_matrix_aliases_keep_shape_facts_on_the_tensor_substrate.case`, `…/matrix_shape_measures_match_or_diagnose_inner_sides.case` (known-failing `Tests/known-failing.tsv:59-60`, owner #6624 c10, reason text "unbuilt const generics … E0003" is **stale**: the symptom is now the P1 ICE / P2 erasure); `Tests/UI/matrix_measure_inner_mismatch.jet`; `Tests/ui_nodiag_census.tsv:166`; `Tools/AgentEval/DomainFoundations/PrimArrays/Pkg/dtype_generic.jet:3` (`Tensor<T>` used as if element-typed)|The substrate's own proofs are red.|
|F20|Editor grammars|`Tools/Editors/jet.tmGrammar`, `Tools/Editors/TreeSitter/grammar.js` (+ generated `src/grammar.json`), `Tools/Editors/Vscode/Syntaxes/jet.tmLanguage.json`, `Tools/Editors/Zed/languages/jet/highlights.scm`|No shape-specific rules (none are needed unless B1 adds a form).|
|F21|Tiers|No `core.compute` or Tensor reference in `Compiler/JetEval` or `Compiler/JetWasm`. Compute runs as ordinary Core Jet on every tier.|A Core-side boundary check is single-implementation by construction (I9).|

### 1.3 Disposition of the prior review's findings

|Prior|Claim|Status now|
|---|---|---|
|A1 erased→shaped unchecked|holds (P3, F9)|confirmed|
|A2 head tests duplicated|holds; the count is nine (F6), not the copies it listed|confirmed, widened|
|A5 free names unchecked|holds (P4, F10)|confirmed|
|A6/A7 product rule twice, E2512 inline|holds (F13, F14)|confirmed|
|A8 no spec|holds (F18)|confirmed|
|A9 run-time error fieldless|holds (F3)|confirmed; plus the positional-ABI cost it missed|
|A10 "symbols are substituted by inference"|**false**: `Substitution.jet:281,340` (P6, P8)|refuted|
|Verdict "Conditional pass"|rests on a substrate that ICEs (P1) and never yields facts (P2)|**withdrawn**|
|B2=A "declared `<batch: Int>`"|number params are build-time (F17), so a data-dependent batch cannot be one|**rejected as the sole answer**|
|B1=A "`Matrix<batch, 784>`, no syntax"|collides with the ratified value-matrix `Matrix<R,C,T,Layout>` (§1.4)|blocked on B6|

### 1.4 Ratified rulings that bind P29

|Ruling|What it fixes|Bearing|
|---|---|---|
|D-COMPUTE-TYPE1|One Tensor owner; optional static shape facts checked in sema; run-time shapes through typed fallible ops; `Vec<N>`/`Matrix<M,N>` as fixed-shape forms over the same substrate, zero-copy|P29 extends this. No second tensor type.|
|D-COMPUTE-TENSOR-STORE1|Tensor is Core-private, built only through `core.compute`|The boundary check lives in `Core/Compute`.|
|D-META-SPELL1 / D-MODULE-COMPTIME-PARAM1|`<N: Int>` is a build-time number parameter; the annotation decides the kind, not casing|A comptime name cannot hold a loaded batch size.|
|D-ARRAY-MAT21 / D-ARRAY-MATOPS1|`Mat2…Mat4` become aliases of `Matrix<N, N>`; one element-generic `Matrix<R,C,T=Float,Layout=.ColumnMajor>` value family|**Conflicts** with compute's 2-argument shaped-Tensor `Matrix<M,N>` (F15). Two ratified meanings for one head → ballot B6.|
|D-LOWFLOAT1|F8E4M3/F8E5M2 only as tensor/lane storage formats|A Tensor element/format slot is coming. Today's `Tensor` holds `[Float]`. The shape spelling must leave room for it (B5).|
|D-MODEL-PACKAGE1|Tensor names, types and shapes are checked at the model boundary|The P29 boundary check must be the same function the model loader calls.|
|Units (`Quantity`, `COMPILER_FACT_DIMENSION: "$dimension"` at `Compiler/JetFoundation/Data/Syntax/CoreSurface.jet:1032`, `PackageFiles.jet:143-149`)|"dimension" already means a physical dimension in Jet|Vocabulary collision; see attack X12.|

---

## 2. Strongest existing solutions

|System|Mechanism|What it gets right|What it costs / where it breaks|Take for Jet|
|---|---|---|---|---|
|**Futhark** size types (Henriksen & Elsman, "Towards Size-Dependent Types for Array Programming", ARRAY 2021; Futhark language reference, "Size types")|Size parameters `[n]`; existential sizes for data-dependent results; size coercion `e :> [n]t` checked at run time|Run-time sizes are first-class names checked by equality, with one explicit dynamic check where a size is unknown. This is exactly "static where known, once at the boundary".|No arithmetic solving beyond syntactic equality; users insert coercions after `filter`-like ops.|**Primary model.** Rigid run-time names, equality only, an explicit coercion as the only boundary.|
|**Rust**: const generics (RFC 2000), `generic_const_exprs` (unstable, tracking #76560); nalgebra `Const<N>`/`Dyn`; ndarray `Ix2`/`IxDyn`; dfdx mixed `Const<N>`/`usize` dims|Compile-time ints in types; a dimension type that is either static or dynamic|nalgebra and dfdx show that one generic code path can mix static and dynamic axes; `Dyn` is the gradual escape.|Const-expression arithmetic has been unstable for years. Monomorphization per extent bloats code. Run-time dims carry no names.|Model `_` as `Dyn`; refuse arithmetic solving.|
|**Swift** SE-0452 integer generic parameters (`<let N: Int>`), SE-0453 `InlineArray`; Swift for TensorFlow (archived)|Build-time ints only|Small, well-scoped static sizes|S4TF never shipped static tensor shapes: dynamic batch sizes made them impractical. This is direct evidence against "comptime-only" (prior B2=A).|Do not make build-time ints the only axis kind.|
|**Zig** comptime ints|Sizes are comptime values; errors appear at instantiation|Simple; zero run-time cost|No run-time sizes in types; errors are late and per instantiation.|Same lesson as Swift.|
|**Go / Gonum** `mat`|Run-time only; panics `mat: dimension mismatch`|No type-system cost|Panics, no static checking, no axis names|Jet already beats this with typed `ComputeError`; keep it typed, never a panic.|
|**OCaml** Owl (dynamic); GADT phantom naturals|Owl checks at run time; GADTs encode sizes in types|GADTs prove phantom indices erase cleanly.|Phantom naturals are unusable for real batch sizes.|Erase phantoms at one point (§3.6).|
|**Haskell** Hasktorch typed tensors (`Tensor device dtype shape`), `ghc-typelits-natnormalise`|Type-level `Nat` lists; `someNatVal` reifies run-time sizes existentially|Whole-shape variables; dtype and device in the type|Needs a solver plugin for arithmetic; error messages are notoriously poor; heavy beginner cost.|Take the whole-shape variable; reject the solver.|
|**Dex** (Paszke et al., "Getting to the Point: Index Sets and Parallelism-Preserving Autodiff for Pointful Array Programming", ICFP 2021)|Array types indexed by index sets `n=>m=>Float`|Axis identity is a type, so mixing axes is a type error.|A full dependent-ish language. Index-set types are not a fit for Jet's beginner surface.|Axis *identity* (not just extent) matters for named axes.|
|**jaxtyping** (`Float[Array, "batch 784"]`, `#` broadcastable, `*` variadic)|Run-time checking with a per-call memo: the first occurrence of `batch` binds, later ones check|The best UX for named axes in the ML ecosystem; failures name the axis.|Run-time only. Implicit binding means a typo (`bacth`) silently binds a second axis. It checks on every decorated call, not once.|Take first-binds/later-checks semantics for the boundary, *statically scoped*, and add a singleton-name error.|
|**PyTorch** named tensors (prototype)|Names propagate through ops at run time|Readable names|Has stayed a prototype for years; name propagation across hundreds of ops was the cost that stalled it.|Names never drive op semantics or broadcasting in Jet.|
|**xarray**|Broadcast and align by name|Powerful for labeled data|Semantics change by name, which hides behavior.|Explicitly rejected for Jet (pillar 8).|
|**Julia** StaticArrays (`SMatrix{3,3}`) / NamedDims|Static sizes as type parameters; names as wrappers|Fast small fixed sizes|Separate types for static and dynamic forms|Do not add a second tensor type (D-COMPUTE-TYPE1).|
|**Ada** constrained array subtypes|A conversion to a constrained subtype checks bounds and raises `Constraint_Error`|A decades-old "check once at the subtype boundary" discipline|Exception-based|The boundary is an explicit conversion with a typed failure.|
|Gradual typing (Siek & Taha, 2006)|A consistency relation with an unknown type `?`; casts at boundaries|A principled `_` axis|Implicit casts hide failure points|Use the `_` consistency rule, but keep the cast *explicit* (B3).|

Not relevant beyond a line: Koka (effects, no sized arrays), Roc (no sized types), seL4 (proof-level, not a type-system surface).

---

## 3. Unified single-mechanism architecture

### 3.1 One fact, one head, one representation

- **Fact.** A tensor's static shape is an ordered list of axis measures on the
  one `Tensor` head.
  - The erased `Tensor` (no shape argument) stays the beginner default.
  - The erased form also covers every untyped call.
- **Representation: no new `Type` variant.**
  - The shape becomes one argument of `Type.Apply{"Tensor", …}`, carried as a
    new `Measure.Axes{axes: [Measure]}`.
  - A whole-shape variable is a `Measure.Symbol` of kind `"axes"`.
  - Measured cost: exhaustive `Type` matches mention `.Measure(_)` on about
    **898 lines**, while `Measure` variant arms (`.SignedLiteral(`) appear on
    **14 lines in 7 files**.
  - Extending `Measure` is the cheap, contained change; a new `Type` variant
    would touch the compiler everywhere.
- **Kinds unify.**
  - Shape and length are the same concept: a build-time integer measure. Today
    the `"shape"` kind (`Parser/Types.jet:1052`, `Types.jet:2346`) and the
    `"length"` kind (`Parser/Types.jet:1085-1091`) are separate.
  - After this change one measure kind carries an *axis* sort: literal,
    build-time name, run-time name, or `_`.
- **One owner.**
  - One JetFoundation module owns the rank/head question, the axis unifier and
    the printer, replacing the nine head tests in F6.
  - Every other site calls the owner. A guard forbids `"Vec"`/`"Matrix"` string
    tests outside it.

### 3.2 Four axis sorts

|Sort|Spelling (pending B1/B2)|Meaning|Check|
|---|---|---|---|
|Literal|`784`|Known extent|Equality at compile time|
|Build-time name|`<n: Int>` (ratified)|Folded to a literal per instantiation by `sema_type_resolve_measure` (`TypeRelations.jet:2662-2688`)|Same as literal after folding|
|Run-time name|`<batch: Axis>` (B2, new Core bound name reusing the ratified `<Name: Bound>` slot)|Rigid, phantom, **never monomorphized**; one extent per call, unknown at build|Equality of names at compile time; the extent is checked only at the boundary|
|Unknown|`_` (B1: a new spelling inside the axes list)|Gradual axis (Rust `Dyn`)|A known axis may flow into `_` freely. `_` into a known axis is a compile error that points at the boundary.|

Consequences:

- `Vec`/`Matrix` either become Core-declared aliases of `Tensor<[n]>` and
  `Tensor<[m, n]>` or are deleted (B6). The compiler-generated names in F15 go
  either way.
- A body may read a run-time axis as a value (`batch` → `Int`). It lowers to a
  read of `shape[i]` of the first parameter that mentions the axis or, for a
  declared axis that no parameter mentions, of the tensor its first `shaped`
  mention checked (§3.5). That read is deterministic and adds no hidden state.
- A run-time axis that appears only in the return type is an error, like Rust
  E0207. A function that produces a new data-dependent extent returns `_`
  (a future B-ballot may add Futhark-style existentials).

### 3.3 One checking rule

The rule is `axes_unify(expected, offered, ^bindings) -> AxisMismatch?`, in
JetFoundation.

- **Where it is used:**
  - argument passing and returns (`TypeRelations.jet:1142-1154` replaced);
  - bindings and inference (`Substitution.jet` gains `Measure.Axes`/`Symbol`
    binding beside the working `Apply` number-argument path of P8b);
  - generic instantiation of Core signatures.
- **Rules:**
  - Equality only.
  - A literal equals a literal.
  - A name binds once per call and then must match.
  - Build-time arithmetic folds; unfoldable arithmetic matches only on
    syntactic identity after normalization, and otherwise mismatches. It is
    never assumed equal. This is finding C57 of the 2026-11-24
    greenfield-language review (uncommitted local review notes), whose fix
    reads: "Equalities and constants are checked while compiling; arithmetic
    is checked at the boundary."
  - Rank mismatch is its own message.
- **Output:** the mismatch names the axis position, both spellings and, for a
  named axis, its binding site.

### 3.4 Op shape rules live in Core signatures, not the compiler

Op shape rules are ordinary generic signatures in `Core/Compute/Compute.jet`.
That honors pillar 5, and a third-party tensor library gets the same checks.

```jet
// Proposed spelling, pending the shape-spelling and axis ballots.
matmul: fn<m: Axis, k: Axis, n: Axis>(left: Tensor<[m, k]>, right: Tensor<[k, n]>) -> Tensor<[m, n]> ComputeError!
add: fn<s: Axes>(left: Tensor<s>, right: Tensor<s>) -> Tensor<s> ComputeError!
```

- Erased arguments bind every axis to `_`. The result is erased, and the
  existing run-time check inside the op still runs. Beginner code is unchanged.
- **Broadcasting** with unequal static shapes yields an erased result in this
  card. A jaxtyping-style broadcastable-axis marker is future work, not P29.
- **Names never alter semantics.** They do not drive broadcasting, alignment or
  reduction (contrast xarray and PyTorch named tensors).
- `Binary.jet:57-70,425-440` and `Returns.jet:159` are **deleted**. `*` on
  shaped tensors becomes an ordinary operator hook declared in Core that calls
  `matmul`. Its shape error comes from the generic call check, so no special
  case remains.

### 3.5 The boundary is explicit, in Core, and runs once

```jet
// Proposed spelling, pending the shape-spelling, axis and boundary ballots.
use compute: core.compute

forward: fn<batch: Axis>(x: Tensor<[batch, 784]>, w: Tensor<[784, 10]>) -> Tensor<[batch, 10]> compute.ComputeError! {
    compute.matmul(x, w)!
}

// `batch` is declared here (B2 = C). No parameter mentions it, so the first
// `shaped` that mentions it binds it; the second mention is checked.
classify: fn<batch: Axis>(raw: Tensor, raw_labels: Tensor, weights: Tensor) -> [Int] compute.ComputeError! {
    x: compute.shaped<[batch, 784]>(raw)!
    labels: compute.shaped<[batch]>(raw_labels)!
    w: compute.shaped<[784, 10]>(weights)!
    logits: forward(x, w)!
    compute.shape(logits)
}

run: fn() {
    raw: compute.zeros([32, 784]) !! panic("alloc")
    raw_labels: compute.zeros([32]) !! panic("alloc")
    weights: compute.zeros([784, 10]) !! panic("alloc")
    shape: classify(raw, raw_labels, weights) !! {
        print("{err}")
        return
    }
    print(shape)
}
```

- **Signature.** `compute.shaped` is the one boundary:
  `fn<s: Axes>(tensor: Tensor) -> Tensor<s> ComputeError!`. It is implemented
  once in `Core/Compute/Compute.jet` and compiled like all Core, so the same
  code runs on O0, O1, O2, AOT and web (F21). Its cost is O(rank) once.
  Downstream code trusts the fact and pays nothing.
- **Pattern semantics.** Every run-time axis is declared (B2 = C). Within the
  scope that declares it, an axis that a parameter mentions is bound by that
  parameter (§3.2). An axis that no parameter mentions, like `batch` in
  `classify`, is bound by its first mention in a `shaped<…>` type argument to
  the observed extent, and callers never supply it. Later mentions check
  against that binding. This is jaxtyping's memo with lexical scope and
  declared names. A failure therefore names the axis: "axis `batch` (axis 0)
  of `labels` is 31, but `batch` is 32 from `x`".
- **Typo guard.** Because every run-time axis is declared, a misspelled
  mention (`bacth`) is an unknown name (§3.7), never a second axis. A declared
  run-time axis mentioned only once in its scope binds but checks nothing, and
  is refused as well. `forward` mentions `batch` in `x` and the result, and
  `classify` in `x` and `labels`, so both pass. Together these close
  jaxtyping's typo hole.
- **Failure payload (B4).** The failure carries
  `{axis_name, axis_index, expected, actual}`.
- **Model loading.** The model-package loader (D-MODEL-PACKAGE1) calls the
  same function, so there is no second boundary.

### 3.6 One erasure point (fixes the I2 ICE)

- **Where.** At the sema→TIR boundary, one JetFoundation function maps every
  Tensor-family type to the Core `Tensor` record row. That covers `Tensor<…>`,
  `Vec`, `Matrix`, axis variables and `Tensor<T>`. IR never sees an axis
  (F16).
- **Structural proof.** The IR dump of a shaped function equals the dump of
  the same function written erased. It is deterministic, so it gates; timings
  are recorded but do not gate.
- **Second copy.** The duplicate field list at `CompilerOwned.jet:73` is
  generated from `CoreRecordRows.jet`.

### 3.7 Diagnostics (I4)

- **New code: static axis mismatch.**
  - The registered row is `TensorAxisMismatch`, with fields for the axis
    index, axis spelling, expected and offered.
  - What/why/fix: "the axis `batch` here is 784 but `forward` needs `batch`
    from `x`"; fix: pass a tensor with that axis, or check it with
    `compute.shaped`.
  - It needs a UI snapshot.
- **Erased value into a shaped slot.** This gets its own code and points at
  `compute.shaped`.
- **E2512 retires with the product special case.** "Never reuse a code for a
  new meaning" forbids widening it. `Tests/UI/matrix_measure_inner_mismatch.jet`
  re-targets the new code.
- **Unknown names.** An unknown axis name extends the E0963 walk
  (`TypeRelations.jet:2172-2200`) into `Measure` arguments.

### 3.8 Tiers (I9)

- Static checks are sema-only.
- The boundary and every op check are Core Jet, so all tiers share one
  implementation.
- The comptime tier has no `core.compute` support today (F21). The example's
  `#run` applicability must be stated in the criterion text, not silently
  dropped.

---

## 4. Adversarial attack matrix

|#|Claim under attack|Attack|Evidence|Mitigation / verdict|
|---|---|---|---|---|
|X1|"Static shapes are already checked; P29 adds names"|Nothing shaped compiles today|P1 ICE on any shaped param (I2); P2 producers erase; P3 unchecked|**Stage 0 is mandatory.** It repairs the substrate under #6624 c10 (which owns rows 59-60) before any named-axis work. #7024 is blocked by #6624.|
|X2|"`batch` can be a declared `<batch: Int>`" (prior B2=A)|`<N: Int>` is build-time (D-META-SPELL1). A loaded batch size is a run-time extent. Monomorphizing per batch is impossible.|F17; Swift/S4TF history (§2)|Add a run-time axis sort (B2=C). Keep `<n: Int>` for true constants.|
|X3|"Inference will bind names"|Shape measures never bind|`Substitution.jet:281,340`; P6, P8|Bind `Measure.Axes`/`Symbol` beside the proven `Apply` path (P8b). Test both call orders.|
|X4|"`Matrix<batch, 784>` needs no new syntax" (prior B1=A)|The `Matrix` head has two ratified meanings: compute's shaped Tensor and core.math's `Matrix<R,C,T,Layout>` value family|§1.4|**Ballot B6** before any spelling work.|
|X5|"`Tensor<[batch, 784]>` is just a type argument"|`[…]` in type position parses as a list type (P5)|`Parser/Types.jet:1046-1091`|Head-directed parse: in the Tensor shape slot, `[…]` is an axes list. A guard asserts that no other head accepts it. Spelling goes on ballot B1.|
|X6|"Variadic `Tensor<m, n>` is simpler than a bracket"|Variadic dims cannot express "same whole shape, any rank" for elementwise ops without variadic generics|§3.4 `add<s: Axes>`|The bracket wins on expressiveness. Recorded as the B1 trade-off.|
|X7|"An implicit boundary check is friendlier"|It hides a failure point in an ordinary call. It forces either a panic (against #6624 c3's typed errors) or an invisible fallible call (against pillar 8).|§2 gradual typing, Ada|Explicit `compute.shaped` (B3=C); its cost is O(rank) once.|
|X8|"Explicit `shaped` is too much friction" (pillar 3)|Fixed-shape weights are common, and wrapping literal producers is ceremony|`ComputeModels.jet:183-266` special-cases `vec`/`matrix` literals today|Open gap G-PROD (§5.4). The first build accepts `shaped` on producers. The literal special case is deleted, not extended (pillar 5).|
|X9|"Names make errors better at zero cost"|A name may be a typo that silently binds a second axis (the jaxtyping hazard)|§2|Run-time axes are declared (B2 = C), so a typo is an unknown name; a declared axis mentioned once in its scope is refused (§3.5). A UI snapshot proves each.|
|X10|"Symbolic arithmetic `(n * 2)` can be checked"|A solver is a compile-speed and diagnostics trap (Hasktorch needs a plugin; Rust's version is unstable for years)|§2|Equality after constant folding only. Otherwise compare syntactically or mismatch; never assume.|
|X11|"Names can drive broadcasting/alignment"|Behavior would change with a rename (xarray); PyTorch's propagation never left prototype|§2|Names are check-only. Broadcasting of unequal shapes yields `_`.|
|X12|"Call them dimensions"|"dimension" is the units concept (`$dimension`, `Quantity`), and "shape fact" is the record-shape concept in `jet inspect`|`CoreSurface.jet:1032`, `PackageFiles.jet:143-149`|Use the vocabulary **axis** and **extent** in code, diagnostics and spec. The card title may keep its prose.|
|X13|"Add a payload to `ComputeError.Shape`"|`ComputeError` is matched positionally by native providers (`Compute.jet:34`), and `ComputeErrorDetail.jet:16` tests `== .Shape`|F3|Ballot B4: a payload on `.Shape` (native providers report it without a name; only `shaped` fills the name) vs a separate error type. The I8 cost is weighed in the ballot.|
|X14|"Shape facts are free at run time"|Unproven. Monomorphization per extent or per axis variable would bloat code.|F16 has no erasure today|Erase at one point. Axis parameters are excluded from the specialization key. The structural IR-equality check (§3.6) proves it.|
|X15|"Vec/Matrix are user-visible Core types"|They are compiler-generated names with no Core declaration, and nine head tests special-case them|F6, F15|Core declares them as aliases, or they are deleted (B6). The guard bans head-string tests outside the owner.|
|X16|"Mat2/Mat3/Mat4 are aliases over the shape substrate"|They are separate structs; the doc comment is false|`MathLayout.jet:35-41` vs `Core/Math/Math.jet:6494,7058,7205`|Fix the comment in Stage 0. The alias move stays with D-ARRAY-MAT21's owner card.|
|X17|"`Tensor<T>` is an element type"|Tensor stores `[Float]`, yet an agent eval treats `Tensor<T>` as element-typed and the type ICEs (P1b)|`dtype_generic.jet:3`; D-LOWFLOAT1|B5: element/format is out of P29 scope, but the shape slot must leave room for it. In Stage 0 `Tensor<T>` is rejected in sema rather than allowed to ICE.|
|X18|"One meaning across tiers"|Run-time checks could diverge per backend|F21: no JetEval/JetWasm Tensor code|The check is Core Jet. The example's golden runs on o0, o1 and o2 plus web where the examples runner covers it, with any `<stem>.<tier>.out` exception justified.|
|X19|"The 2026-12-05 audit closes c1"|Its verdict rests on refuted A10 and on a substrate that ICEs. Its rows and ballots never reached Tower.|§1.3|This review supersedes it. c1 needs this review plus the rows and ballots below on Tower.|
|X20|"Known-failing rows describe the failure"|Their reason says E0003, but the real failure is an ICE plus erasure|`Tests/known-failing.tsv:59-60`|Correct the reason under #6624 (its owner). Removing a row needs a real passing run.|
|X21|"Bootstrap needs staging"|Does the compiler's own source use shaped types?|Compiler-source uses of `Matrix<`/`Vec<` are in strings and tests only (grep of F6 sites)|Single-stage: a new `Measure` variant is ordinary code the seed compiles. Re-verify with the batch's `--rebuild-core` build.|

---

## 5. Verdict and binding cutover

### 5.1 Verdict

**CONDITIONAL PASS.** The conditions are a green Stage 0 plus ratified
ballots B1–B4 and B6. c1 requires that the review "passes"; it does so only
once both conditions hold, and until then no build commit lands.

- P29's intent holds: static equality checking plus one explicit run-time
  boundary is the Futhark/Ada consensus, and it is cheap.
- Its title spelling does not parse.
- Its comptime reading cannot express its own flagship example.
- Its substrate violates I2 today.
- The conditions above are a hard gate on every build commit.

### 5.2 Stages

|Stage|Content|Owner|Gate|
|---|---|---|---|
|0|Erasure point (§3.6) ends the ICE. Literal shapes flow (P2). Erased→shaped is checked (P3). Symbolic family widening is fixed (P7). Rows 59-60 pass. MathLayout comment fixed. `Tensor<T>` rejected in sema.|#6624 c10 (+ new criteria there)|Both cases pass on o0, o1 and o2; the IR-equality check passes|
|1|Owner ballots B1–B6|owner|Ratified|
|2|Axis owner module; `Measure.Axes`; unifier; inference binding; unknown-name walk; new diagnostics|#7024|Cases + UI snapshots|
|3|Core signatures carry axes (`matmul`, elementwise, `transpose`, `reshape`, reductions); `compute.shaped`; payload per B4; product special case deleted|#7024|Goldens on every tier|
|4|Spec section, core-library entries, grammars, example|#7024|c4|

### 5.3 Binding cutover table

|Action|Path|What|
|---|---|---|
|Modify|`Compiler/JetFoundation/Source/Types/Types.jet:252-334,1579-1590,2346-2454,2612-2636`|Add `Measure.Axes`; one rank/head owner; symbolic shapes join the family; printer prints names and `_`|
|Modify|`Compiler/JetFoundation/Source/Types/TypeIDOps.jet:268-321,449-452,526-529`|Interned twins call the owner; delete the copied rank tables|
|Add|`Compiler/JetFoundation/Source/Types/TensorAxes.jet` (name indicative)|`axes_unify`, `AxisMismatch`, the erasure function. Sole holder of head knowledge.|
|Modify|`Compiler/JetParser/Source/Parser/Types.jet:1046-1147`|Head-directed shape slot through the owner; `[…]` axes list in that slot only (per B1); one measure kind|
|Modify|`Compiler/JetSema/Source/Sema/TypeRelations.jet:1142-1154`|Replace the free relation with `axes_unify`; `_` consistency; erased→shaped is an error pointing to `compute.shaped`|
|Modify|`Compiler/JetSema/Source/Sema/TypeRelations.jet:1866-1881,2168-2220,2648-2723`|Carrier list from the owner; unknown axis names diagnosed; run-time axis resolution|
|Modify|`Compiler/JetSema/Source/Sema/Inference/Substitution.jet:189-203,267-281,327-340`|Bind and substitute axis symbols and whole-shape variables|
|Modify|`Compiler/JetSema/Source/Sema/Casing.jet:285-294`|Exempt `Axis` params like number params|
|Delete|`Compiler/JetSema/Source/Sema/Expressions/Binary.jet:57-70,425-440`; `Statements/Returns.jet:159` call|Product special case and inline E2512|
|Delete|`Compiler/JetSema/Source/Sema/Calls/ComputeModels.jet:183-266`; `Calls/Direct.jet:1410` call|Literal-argument alias special case (pending G-PROD)|
|Modify|`Compiler/JetSema/Source/Sema/CoreUsage.jet:303-313,411-419,811-813`; `PublicAPI.jet:427`|Remove the compiler-generated `Vec`/`Matrix` names (per B6); use the owner|
|Modify|`Compiler/JetIR/Source/BuildExpr.jet:5423,5439` region; `Compiler/JetIR/Source/CompilerOwned.jet:73`|Call the erasure function; generate the field list from `CoreRecordRows.jet:1108-1115`|
|Modify|`Compiler/Prelude/Diagnostics.jet:20864-20890`|Retire `MatrixShapeMismatch`/E2512. Add the axis-mismatch and erased-into-shaped rows with new codes.|
|Modify|`Core/Compute/Compute.jet` (35-104, op signatures 134-639); `Core/Compute/Solve.jet:122-203`|Axis-generic signatures; `shaped`; failure payload per B4 at every `.Shape` site|
|Modify|`Compiler/JetFoundation/Data/Syntax/Spellings.jet` (rows near 41-42)|Register the shape slot form, the `_` unknown-axis spelling and the `Axis`/`Axes` bounds if B1/B2 ratify them (I7)|
|Modify|`Compiler/JetFoundation/Data/Syntax/MathLayout.jet:35-41`|Make the doc comment true|
|Add|`Docs/Spec/spec.md` "Tensor shapes" section|Axis sorts, unify rule, boundary, erasure, the no-names-in-semantics rule|
|Modify|`Docs/Spec/Reference/core-library.md:1334-1405`|Axis-generic signatures, `shaped`, failure payload|
|Modify|`Tools/Editors/jet.tmGrammar`, `TreeSitter/grammar.js` (+ regenerated `src/grammar.json`), `Vscode/Syntaxes/jet.tmLanguage.json`, `Zed/languages/jet/highlights.scm`|Only if B1 adds a form; otherwise record "no grammar change" with a grammar test|
|Add|`Examples/Math/Compute/NamedAxes.jet` + `.out`|A static pass, a static mismatch (in a UI snapshot, not the example) and a run-time `shaped` failure printing the axis name|
|Add|`Tests/Cases/ComputeParity/…` cases: inference binds axes; erased→shaped rejected; `_` consistency; singleton typo; rank mismatch; build-time `<n: Int>` folding; IR equality shaped vs erased|Feature proofs|
|Add|`Tests/UI/` snapshots for each new code; re-target `Tests/UI/matrix_measure_inner_mismatch.jet`; update `Tests/ui_nodiag_census.tsv:166`|I4|
|Modify|`Tests/known-failing.tsv:59-60`|Correct the stale reason now; remove only after a real pass (#6624)|
|Modify|`Examples/Math/Compute/ComputeErrorDetail.jet/.out`; `Tools/AgentEval/DomainFoundations/PrimArrays/Pkg/dtype_generic.jet`|Follow B4 and B5 in the same change (greenfield)|
|Add|Guard in `Tests/Guards/`|No `"Vec"`/`"Matrix"`/`"Tensor"` head-string tests outside the owner module|

- **Copies deleted:** six head-test sites (F6 minus the owner), two rank-table
  copies, the product rule twice, the inline E2512, the literal-producer
  special case, and the `CompilerOwned.jet:73` field copy.
- **Bootstrap:** single-stage (X21). Rebuild with
  `jet build --profile dev Compiler -- --rebuild-core`.

### 5.4 Gaps → criterion rows (to attach as criteria; workers do not write Tower)

On #7024:

1. **Blocked by #6624 c10.** Named-axis work starts only after the Stage 0
   rows pass.
2. **One owner.** A single JetFoundation module decides tensor-family heads,
   ranks and axis equality. A guard proves that no other compiler source tests
   head strings.
3. **Erasure.** Shaped and erased tensor types lower to the same IR. A
   deterministic IR-equality case proves it on o0, o1 and o2.
4. **Inference.** Axis names and whole-shape variables bind from arguments in
   either argument order.
5. **Boundary.** An erased tensor reaches a shaped slot only through the
   boundary function, with a registered diagnostic and snapshot otherwise.
6. **Op rules in Core.** Op shape rules are Core signatures, and the compiler's
   matrix-product special case and E2512 are deleted.
7. **Typo guard.** An undeclared run-time axis name is an unknown-name
   diagnostic, and a declared run-time axis mentioned once in its scope is a
   diagnostic; each has a snapshot.
8. **Vocabulary.** Code, diagnostics and spec say "axis" and "extent", never
   "dimension", for tensors.

On #6624, attached to c10's scope:

9. **I2.** Any Tensor-family parameter (`Vec<3>`, `Matrix<2, 3>`,
   `Tensor<F32>`) compiles without an internal compiler error or is rejected in
   sema.
10. **Known-failing reasons.** The reason text of rows 59-60 matches the
    observed failure.

Open gap G-PROD, decided at Stage 3: does a literal producer (`zeros([784, 10])`)
yield a static shape through a general mechanism (a `#run`-known argument
typed into the result), or only through `shaped`? The first build uses
`shaped`, and the friction is recorded on the card.

### 5.5 Ballots (owner gates, each with alternatives)

|Ballot|Question|Options|Recommendation|
|---|---|---|---|
|B1|Shape spelling, including the `_` unknown-axis spelling inside the axes list (a new user-typable form, I7)|A `Tensor<[batch, 784]>` one bracketed axes argument, with `_` for an unknown axis; B variadic `Tensor<batch, 784>`; C keep only `Vec`/`Matrix`|**A**: the only option with whole-shape variables (X6). Element type is not in this ballot (B5).|
|B2|What a name is, including the new Core bound names `Axis` (one run-time axis) and `Axes` (a whole shape), both user-typable (I7)|A build-time `<n: Int>` only; B implicit binding of free names; C declared run-time `<batch: Axis>` and whole-shape `<s: Axes>` alongside `<n: Int>`, with a body-bound axis declared the same way (§3.5)|**C**: A cannot express data batches (X2); B is jaxtyping's typo hole (X9).|
|B3|Boundary|A implicit, the call becomes fallible; B implicit, panic; C explicit `compute.shaped<…>(t)` → `ComputeError!` with first-binds/later-checks|**C** (X7)|
|B4|Failure carrier|A payload on `ComputeError.Shape` (`axis_name`, `axis_index`, `expected`, `actual`); B separate `ShapeError` type|**A**: one carrier (I8). Native providers fill `axis_name` empty. `.Shape` matches migrate in the same change.|
|B5|Element/format slot|A out of scope, but the shape argument must not block a leading element slot; B now|**A**. D-LOWFLOAT1 makes B inevitable later. Its own card is filed, not folded in.|
|B6|`Matrix` head ownership|A compute keeps `Matrix<M,N>` as a shaped Tensor alias; B core.math's `Matrix<R,C,T,Layout>` value family owns `Matrix` and compute uses `Tensor<[m, n]>`; C rename one|**B**: resolves the D-COMPUTE-TYPE1 vs D-ARRAY-MATOPS1 collision. Rank-changing and placement-changing conversion stays explicit.|

No new card is filed by this review. Workers do not write to Tower, and every
gap above maps to #7024, #6624 or a ballot.
