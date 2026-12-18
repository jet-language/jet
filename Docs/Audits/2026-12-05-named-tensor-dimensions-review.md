# Named tensor dimensions: design review (`#7024`, P29 / C57)

Date: 2026-12-05

## 1. The proposal and what Jet has today

Proposal item P29 (Greenfield Language Proposal, 2026-11-24, Part 2):

> `Tensor<F32, [batch, 784]>`; static shapes checked at compile time, dynamic
> ones once at the boundary. Change for Jet: add dimension names to those
> facts. Why: shape errors name the dimension, not an index.

The first review (C57 of the 2026-11-24 greenfield review) attacked the
solver cost and limited the claim: equalities and constants are checked while
compiling, and arithmetic on dimensions is checked at the boundary.

**Prior art.**

- jaxtyping (`Float[Array, "batch 784"]`): names are strings checked at run
  time per call, with a per-call memo binding each name once.
- Dex and Hasktorch: index sets and type-level naturals, checked statically,
  with unification over names.
- PyTorch named tensors: names are run-time labels that a broadcast aligns
  by name. Their prototype was abandoned largely because every operation
  needed name-propagation rules.

What P29 should take: names bound once per signature and compared by
equality, as in Dex and jaxtyping. It should not take name-aligned
broadcasting.

**What Jet has today.**

- There is no named dimension anywhere.
- Static shape facts exist only on the two shaped aliases `Vec<N>` and
  `Matrix<M, N>`. Their type arguments are *shape measures*: an integer, a
  name, or `(a + b)` / `(a * b)`.
- `Tensor<T>` takes at most one argument. That argument is not an element
  type with storage meaning: the one storage record is `Tensor{shape: [Int],
  data: [Float], numeric_profile, …}`, so `F32` is a numeric profile, not a
  type argument.
- The only static shape check is the matrix product inner side (E2512), and
  it fires only when both sides are integer literals.

## 2. Every place the shape fact or a shape operation lives today

| # | Fact or operation | Where | Copies |
| --- | --- | --- | --- |
| 1 | Which heads take shape measures, and their rank (`Vec` → 1, `Matrix` → 2) | rank table: `Compiler/JetFoundation/Source/Types/Types.jet:2356, 2404, 2425`; `TypeIDOps.jet:272, 308`. Head-name tests: parser `Compiler/JetParser/Source/Parser/Types.jet:971, 1063`; knowledge `Types.jet:2605`; product `Compiler/JetSema/Source/Sema/Expressions/Binary.jet:61, 428` | **5** rank tables and **5** head-name tests of one fact |
| 2 | Parse a shape argument | `Parser/Types.jet:965-975` (`shaped`), `parser_parse_measure` `:1012-1052` | 1 |
| 3 | Project a type to its measures, and to literal extents | `Types.jet` `compute_shape_measures(_apply)`, `compute_shape_dimensions` (syntax tree); `TypeIDOps.jet:268-297` `type_id_compute_shape_measures`, `type_id_compute_shape_dimensions` (interned) | 2 (one per type representation) |
| 4 | Which types are the Tensor family | `Types.jet:2394-2420` `is_compute_tensor_family`, `is_compute_tensor_application`; `TypeIDOps.jet:299-320` `type_id_is_compute_tensor_family`; `Types.jet:2423` `is_compute_shape_type` | 3 |
| 5 | Facts from constructors (`compute.vec(3, x)` gives `Vec<3>`) | `Compiler/JetSema/Source/Sema/Calls/ComputeModels.jet:208-230` `sema_call_compute_alias_type`; literal arguments only | 1 |
| 6 | Static check: matrix product inner sides | `Binary.jet:57-70` `sema_expr_matrix_product_type`; `Binary.jet:425-440`, an inline E2512 that compares the same facts again; `Compiler/JetSema/Source/Sema/Statements/Returns.jet:148` (return-type inference) | 2 comparisons of one rule |
| 7 | Shape knowledge entries (`shape.i` plane `Measure`) | `Types.jet:2605-2620` | 1 |
| 8 | Printing a shaped type | `Types.jet:1583`; `TypeIDOps.jet:449, 526`; literal extents only, so a symbolic shape prints as a generic application | 3 |
| 9 | The boundary between the erased and the shaped type | `Compiler/JetSema/Source/Sema/TypeRelations.jet:1054-1058` `sema_type_compute_tensor_compatible`: erased `Tensor` meets every literal-shaped type **in both directions with no check**; a symbolic shape is not in the Tensor family at all (`TypeIDOps.jet:313`) | 1 |
| 10 | What a name in a measure may be | `TypeRelations.jet:2087-2135` `sema_type_unknown_measure_names` / `sema_type_measure_unknown_name` (E0963) run only for fixed-list lengths `[T#N]`, so a free name in a `Vec`/`Matrix` measure is accepted as an opaque symbol; `:2578-2604` `sema_type_resolve_measure` folds constants | 1 |
| 11 | Run-time shape failure | `Core/Compute/Compute.jet`: `ComputeError.Shape` (fieldless), returned at 22 sites; display "Incompatible tensor shape.", debug "compute error: shape mismatch"; `shape: [Int]` on the record | 22 sites, 1 case |
| 12 | Diagnostic | `Compiler/Prelude/Diagnostics.jet:20552` `MatrixShapeMismatch` (E2512) with `left_inner`, `right_inner`, `left_rows`, `right_cols`; emitted through `sema_error("E2512", …)` with interpolated integers, not through the struct | 2 texts |
| 13 | Measure in the IR and codec | `Measure.Symbol` / `.Combined`; `Compiler/JetCodec/Source/BodyCodec.jet:6711-6760` (`body_codec_put_measure`, `body_codec_get_measure`); `Compiler/JetFoundation/Source/Types/TypeNodes.jet:216, 398, 575` | already carry names |
| 14 | Comptime reflection of a number argument | `Compiler/JetSema/Source/Sema/Comptime/Reflection.jet:2213-2222` (literal size only) | 1 |
| 15 | Tests and examples | `Tests/UI/matrix_measure_inner_mismatch.{jet,stderr}`; `Tests/Cases/ComputeParity/ComputeFixedVecAndMatrixAliasesKeepShapeFactsOnTheTensorSubstrate`, `…/MatrixShapeMeasuresMatchOrDiagnoseInnerSides`; `Tests/Cases/UnitFamily/MeasureRulesCoverFixedLengthsAndMatrixShapes`; `Examples/Math/Compute/ComputeTensor.jet`, `ComputeErrorDetail.jet` | — |
| 16 | Docs and grammars | `Docs/Spec/spec.md` has **no** section on `Vec`, `Matrix` or shape facts; `Docs/Spec/Reference/core-library.md` lists `core.compute` only by module; editor grammars `Tools/Editors/jet.tmGrammar`, `TreeSitter/grammar.js`, `Vscode/Syntaxes`, `Zed/grammars` have no shape-argument form | — |

Shaped types are used in **10 files (12 hits)** for `Matrix<…>` and **9 files
(10 hits)** for `Vec<…>`; most of these are the compiler, the fixtures above
and comments. `Tensor<…>` is written once in the repository
(`Tools/AgentEval/DomainFoundations/PrimArrays/Pkg/dtype_generic.jet:3`).

## 3. Attacks

### A1. A dynamic tensor enters shaped code with no check (soundness gap)

The relation in `TypeRelations.jet:1054` lets an erased `Tensor` flow into
`Matrix<3, 4>` with no check: "the erased `Tensor` spelling is the storage
boundary, so it meets every Tensor-family type in either direction".

- Checked with the bootstrap compiler on 2026-12-05:
  `pass_erased: fn(t: compute.Tensor) -> Int { takes_fixed(t) }`, with
  `takes_fixed: fn(x: Matrix<3, 4>)`, has no problems. A tensor of any shape
  enters, and the shape fact is false for the rest of the callee.
- P29's second half ("dynamic ones once at the boundary") therefore has no
  boundary to extend: the boundary has to be built.

The direction shaped → erased must stay free, since it only forgets. The
direction erased → shaped must check every dimension once, at run time, and
fail naming the dimension.

### A2. A symbolic shape is a dead end, and static mismatches name no dimension

Every shape query goes through `compute_shape_dimensions` /
`type_id_compute_shape_dimensions`, which return `None` unless every measure
is an integer literal. Checked with the bootstrap compiler on 2026-12-05:

- `fn<k: Int>(left: Matrix<2, k>, right: Matrix<k, 3>) { left * right }`
  is refused with `Jet.OperatorTypeMismatch`, even though the inner sides
  match. The product rule never sees a symbolic shape.
- `compute.rank(x)` with `x: Matrix<batch, 784>` is refused with
  `Jet.ValueTypeMismatch` ("wants `Tensor` … but this is
  `Matrix<batch, 784>`"). A symbolic shape is not in the Tensor family
  (`TypeIDOps.jet:313`), so it cannot even forget its shape.
- A literal mismatch at a call (`Matrix<5, 4>` into `Matrix<3, 4>`) is
  `Jet.ValueTypeMismatch` naming the two whole types. It does not say which
  dimension differs. Only E2512 names sides, and only for a product.

So the facts that named dimensions add would be refused by every operation
that exists today. The comparison must be measure equality (literal =
literal, name = same name, combined = folded), not a literal projection.
The Tensor family must include symbolic shapes. A shape mismatch at a call or
a product must name the first differing dimension. Following C57, a
comparison involving arithmetic that does not fold is not a compile-time
error; it is left to the boundary.

### A3. Ten spellings of one head table

The head → rank table (row 1) is written five times, and five more sites
test the head name by string. Adding a ranked `Tensor<…>` head would mean
an eleventh edit and invite a missed one. (`CoreUsage.jet:319, 338, 420,
426, 472, 826` list `Vec` and `Matrix` as `core.compute` exports. That is the
export registry, a different fact, and it stays.)

- The cutover makes one function the owner (`compute_shape_rank(name) ->
  Int?`, in `Types.jet`), and every other site calls it.
- The parser tests at `Parser/Types.jet:971, 1063` must call the same owner.
  They must not keep a name list.

### A4. The matrix-product rule is written twice and E2512 bypasses its registry row

`sema_expr_matrix_product_type` (`Binary.jet:57`) decides whether a product
is well formed. The inline E2512 at `Binary.jet:425-440` re-derives the same
facts in order to report.

- The cutover keeps one function that returns either the product type or
  the mismatching pair, and the report is built from the
  `MatrixShapeMismatch` struct.
- That struct gains the dimension *spelling* (`batch`, `784`), not only the
  integer. "Matrix multiplication needs equal inner sides, but these are `k`
  and `j`" is the named error P29 asks for.

### A5. A free dimension name is accepted today, but means nothing

The unknown-measure check (`TypeRelations.jet:2087-2135`, E0963) runs only on
fixed-list lengths. `fn(x: Matrix<batch, 784>)` therefore compiles with an
undeclared `batch`. That `batch` is a rigid opaque symbol: with the bootstrap
compiler on 2026-12-05, passing a `Matrix<2, 784>` to it is
`Jet.ValueTypeMismatch` ("wants `Matrix<batch, 784>` … but this is
`Matrix<2, 784>`"). So an undeclared name is neither rejected nor bound.

Two rules are possible:
- a dimension name must be declared as a number generic
  (`fn<batch: Int>(x: Matrix<batch, 784>)`), and an undeclared name becomes
  an error;
- a name is bound implicitly at its first use in a signature, as in
  jaxtyping and Dex.

Either rule fixes today's silent acceptance. Which one applies is a language
rule and **needs a ballot** (B2).

### A6. `Tensor<F32, …>` assumes an element type the storage doesn't have

`Tensor` stores `[Float]` under a `numeric_profile`. `Tensor<T>` accepts one
type argument (`is_compute_tensor_application`: `args.len() <= 1`), but T
has no storage meaning.

- Taking the proposal literally adds an element-type parameter, and that is
  a storage and API change far larger than "add names to the facts".
- The review scopes P29 to dimension names. Whether `F32` belongs in the
  type is a separate ballot (B4).

### A7. The proposal's spelling is new syntax

`[batch, 784]` in a type-argument list is a parse error today (bootstrap
compiler, 2026-12-05: `Jet.InvalidStatement` "Expected `]` after the list
element type, found `,`" on `fn(x: Tensor<[batch, 784]>)`).

- A shape list inside type arguments needs a Spellings row, parser work, a
  formatter rule, and an update to every editor grammar (row 16).
- The zero-syntax alternative reuses the existing shape measures on the
  existing heads (`Matrix<batch, 784>`), which already parse names. That
  alternative covers only ranks 1 and 2, unless a ranked head is added.

**This choice needs a ballot** (B1).

### A8. The run-time failure has nowhere to put a name

`ComputeError.Shape` has no fields, so a failure at the boundary cannot name
the dimension through it.

- Adding a payload case changes a public Core enum, with knock-on effects on
  `Display`, `Debug`, `transient` and the `ComputeErrorDetail` golden.
- A panic would make every shaped binding a crash site.
- An explicit checked conversion (`compute.shaped(t)` → `Matrix<…>
  ComputeError!`), with the implicit erased → shaped direction removed,
  keeps failures typed. It makes the boundary visible at each site.

**This is a public API choice and needs a ballot** (B3).

### A9. Names must not align broadcasts

PyTorch's named tensors show the cost of name-driven broadcasting. Jet's
`broadcast_to` and the arithmetic operators stay positional. A name is a
static equality fact and a label in errors; it never reorders axes. This
holds without a ballot, because it keeps today's behavior.

### A10. Comptime, codec and IR already carry names

`Measure.Symbol` is encoded by `BodyCodec`, built by `TypeNodes` and
substituted by inference (`Compiler/JetSema/Source/Sema/Inference/Substitution.jet:193, 268, 328`). No IR or codec change is
needed for names. Row 14 (reflection) reports a size only for a literal;
under B2, a named dimension reflects as a binding with no size. That is
correct and needs no change.

## 4. The cutover list

These items do not depend on any ballot answer:

1. Make `compute_shape_rank` in `Types.jet` the one owner of row 1. Delete
   the other four rank tables (`Types.jet:2404, 2425`; `TypeIDOps.jet:272,
   308`; the interned side calls the owner by head name), and route the
   five head-name tests (`Parser/Types.jet:971, 1063`; `Types.jet:2605`;
   `Binary.jet:61, 428`) through it.
2. Add `compute_shape_measures_equal` (measure equality after
   `sema_type_resolve_measure` folding). Replace the literal-only comparisons
   in `Binary.jet` with it, and delete the inline re-derivation at
   `Binary.jet:425-440` in favor of one product function returning type or
   mismatch.
3. Emit E2512 from the `MatrixShapeMismatch` struct, with the measure
   spellings. Update the `.stderr` of `Tests/UI/matrix_measure_inner_mismatch`
   and add a named-dimension UI fixture.
4. The three printers (row 8) print symbolic measures (`Matrix<batch, 784>`),
   through one `compute_shape_text`.
5. The Tensor family (`is_compute_tensor_family`,
   `type_id_is_compute_tensor_family`) includes symbolic shapes, so a
   symbolic-shaped value can forget its shape into `Tensor`.
6. A shape mismatch at a call names the first differing dimension, through
   the same comparison as item 2, instead of the whole-type
   `Jet.ValueTypeMismatch`.
7. `TypeRelations.jet:1054`: the erased → shaped direction stops being free.
   What replaces it is B3.

These items depend on the ballots:

8. B1: either nothing in the parser and grammars (option A), or a shape-list
   type argument with its Spellings row, parser, formatter, `jet.tmGrammar`,
   `TreeSitter/grammar.js`, `Vscode/Syntaxes`, `Zed/grammars` and the
   syntax-surface reference (options B and C).
9. B2: either refuse undeclared names in shape measures, by extending the
   E0963 walk at `TypeRelations.jet:2087` to `Vec`/`Matrix` measures
   (option A), or bind free names in a signature's shape positions
   (option B, a new rule in that walk and in signature inference).
10. B3: the boundary check and its failure.
11. Docs: a new spec section "Tensor shapes" (`Vec`, `Matrix`, named
    dimensions, the boundary); a `core.compute` reference entry; an
    `Examples/Math/Compute/NamedDimensions.jet` with `.out` golden output,
    run on every tier the examples runner covers.

**Copies deleted:** four rank tables and five head-name tests, one duplicate of the
product rule, and the hand-written E2512 text in `Binary.jet` (once the
registry struct emits it).

## 5. Ballots

- **B1. The spelling of a named shape.**
  - (A) No new syntax. Dimension names are shape measures on the existing
    shaped heads: `Matrix<batch, 784>`, `Vec<n>`. Ranks above two stay
    erased.
  - (B) The proposal's `Tensor<F32, [batch, 784]>`: a shape-list type
    argument of any rank, with an element-type argument. This needs B4 = B.
  - (C) `Tensor<[batch, 784]>`: a shape list of any rank with no element
    type. The profile stays a value.
- **B2. What a dimension name is.**
  - (A) A number generic declared in `<…>` (`fn<batch: Int>(x:
    Matrix<batch, 784>)`). An undeclared name in a shape measure becomes an
    error.
  - (B) A name bound implicitly at its first use in a signature's shape
    positions, and equal at every later use in that signature.
- **B3. The boundary from erased `Tensor` to a shaped type.**
  - (A) Implicit, and checked once at run time. A failure is a new
    `ComputeError` case with a payload naming the dimension, its expected
    extent and the actual extent. This changes the public enum.
  - (B) Implicit, and checked once at run time. A failure panics with a
    message naming the dimension.
  - (C) Explicit only. `compute.shaped(t)` returns the shaped type
    `ComputeError!` and checks each dimension once. Writing an erased
    tensor where a shaped one is required becomes a compile error. The
    failure names the dimension, as under (A).
- **B4. An element-type argument (`F32`).**
  - (A) Out of scope for P29. It stays a numeric profile.
  - (B) In scope. This is a storage and API change, to be planned as its
    own card.

## 6. Verdict

**Conditional pass.** The mechanism is sound within C57's limits:
- names are compared by equality;
- constants fold;
- arithmetic that does not fold is checked at the boundary;
- names never drive broadcasting.

The review found three defects in today's code that P29 depends on and
that hold whatever the ballots decide:
- A1: the unchecked erased → shaped direction;
- A2: symbolic shapes compared by literal projection only, so every
  operation refuses them, and call-site mismatches name no dimension;
- A5: undeclared names in shape measures are silently accepted.

The rest of the change is cutover items 1-7. Items 8-11 wait on B1-B4.

**New rows for the card** (Main adds them to Tower):

- **(r5)** "Erased `Tensor` never becomes a shaped type without a check; the
  shaped → erased direction stays free, symbolic shapes included." Proof: a
  UI fixture passing a `compute.Tensor` to a `Matrix<3, 4>` parameter,
  refused or checked as B3 decides, and a `Matrix<batch, 784>` passed to
  `compute.rank`, accepted.
- **(r6)** "Shape facts are compared by measure equality; one owner holds
  the shaped-head rank table; a mismatch names the dimension." Proof:
  `Tests/UI` named and symbolic E2512 fixtures, a call-site mismatch
  fixture, and a guard for a single rank table.

## Finding dispositions

<!-- audit-dispositions:v1 -->
| finding | disposition | target or reason |
| --- | --- | --- |
| A1 | card | #7024 (row r5; boundary form is ballot B3) |
| A2 | card | #7024 (row r6; cutover items 2, 5 and 6) |
| A3 | card | #7024 (row r6; cutover item 1) |
| A4 | card | #7024 (row r6; cutover items 2 and 3) |
| A5 | card | #7024 (ballot B2; cutover item 9) |
| A6 | card | #7024 (ballot B4) |
| A7 | card | #7024 (ballot B1; cutover item 8) |
| A8 | card | #7024 (ballot B3; cutover item 10) |
| A9 | no-action | broadcasting stays positional, which is today's behavior; nothing changes |
| A10 | no-action | Measure.Symbol is already encoded, interned and substituted; nothing changes |
<!-- /audit-dispositions -->
