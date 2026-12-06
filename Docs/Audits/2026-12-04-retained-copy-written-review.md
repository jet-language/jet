# Adversarial Design Review: Every Retained Owned Copy Is Written `.copy()` (`#7062` c9)

- **Date:** 2026-12-04
- **Card:** `#7062` criterion 9: *D-TAKE-AUTOCOPY1 ratified option A: every retained owned copy is written `.copy()`, read-only calls borrow, and last-use transfers move with no mark.* Criterion 10 (added 2026-12-04, "owner instruction refining the card's own c9 rule") and criterion 5 (D-TAKE-MARK-COPY1) both constrain it.
- **Decisions read:** D-TAKE-AUTOCOPY1 (A, ratified 2026-11-29), D-NO-HIDDEN-COPY1 (A, redrafted as A′, ratified 2026-12-01), D-TAKE-MARK-COPY1 (A, ratified 2026-11-28), D-COPY-WORD1, D-FNVAL-COPY1.
- **Audited baseline:** `dev` at commit `a13dd83f94d`. The reviewed change is the c9 zero-build patch, written against `63c43e8168a`, an ancestor of the baseline. Its full working diff applies cleanly to the baseline (`git apply --check`). It touches 61 files (+772/−915).
- **Verdict:** **DO NOT LAND AS WRITTEN.** The direction is right and most of the mechanism can be kept. It can land only as one batch with criterion 10's move-equivalent predicate, a corrected delivery patch, a build with re-blessed snapshots, an I4 code decision, and the cutover listed in §6. The blocking reasons are in §7.

---

## 1. Executive Summary

The patch deletes Jet's two hidden-copy mechanisms:

- **Share on reuse:** an unmarked move whose name is read again became a copy (`SemaOwnershipShareSite`, `share_found`, `CopyFact.Share`, and the second check pass in `FunctionCheck`).
- **View materialization:** a read-only view entering an owning slot became an owned copy (`sema_string_view_materialize`, `sema_stmt_owning_view_init`, `sema_read_view_owning_read`).

In their place:

- An owned name at an owning position that a later use still reads is a diagnostic at the moving site. Each later use gets a label, and a Safe `.copy()` edit is attached.
- A borrowed source (a read parameter, view, place alias or guard) at an owning position is E0120 with the same edit.
- Read calls still borrow, and a last use still moves with no mark.

Each deletion removes a real mechanism (I8), and the registry loses the "`copies: .Explicit` is active" / "cloneable values copy automatically" text. This is the change D-TAKE-AUTOCOPY1 A asks for.

It cannot land as written, for five reasons:

1. **It implements the superseded literal rule.** The patch marks every copy, including `Bool`, `F64`, `U8`, pointers and two-word plain structs. Criterion 10, recorded on 2026-12-04 as an owner instruction, requires move-equivalent plain data to stay implicit, with `Int` excluded. Running the `jet fix` sweep from this patch would write thousands of `.copy()` calls that criterion 10 then has to remove, and no tool removes them. The two ratified decision texts also disagree with each other about `Int` and small scalars (§4.1). That disagreement is an owner-ballot item.
2. **The delivery method in the handoff drops files.** The ShareOnReuse deletion and the `locked.jet` → `retained.jet` rename are staged in the worker tree. `git diff --binary` (the method the handoff states) leaves them out, and that patch fails `git apply --check` on the baseline (`retained.jet: No such file or directory`). `git diff --binary HEAD` applies.
3. **Nothing was built.** Every UI snapshot, the `BodyCodec` tag renumbering and the golden output were written by hand.
4. **One meaning now has two codes (I4).** "A name handed over before its last use, whose copy is unwritten" is E0121 at bindings, fields, returns, elements and arms, but E0209 at take arguments. The E2305 and E0355 registry texts still describe the deleted default materialization.
5. **The spec claims more than the code does.** The new spec text says a copy "is never made on its own, in a lambda or a loop body", yet `sema_ownership_mark_capture_move` still marks cloneable captures `copies_each_pass`, and variadic rest slots still `Materialize`. Criterion 9 says *every* retained owned copy, so these gaps are criterion work, not follow-ups.

---

## 2. Strongest Existing Solutions

| Peer | Primary source | Mechanism | Lesson for Jet |
|---|---|---|---|
| **Rust** `Copy` / `Clone` / moves | [std `Copy`](https://doc.rust-lang.org/std/marker/trait.Copy.html), [Book §4.1](https://doc.rust-lang.org/book/ch04-01-what-is-ownership.html), [E0382](https://doc.rust-lang.org/error_codes/E0382.html) | `Copy` types duplicate implicitly by bitwise copy, with no size cap. Everything else moves, and a deep duplicate is an explicit `.clone()`. Using a value after it moved is **one** code, E0382, wherever the move happened (binding, argument, field, closure). | An implicit-copy class works only if it is honestly "same work as a move". Rust's has no size cap and is not a cost guarantee, and D-TAKE-AUTOCOPY1 rejected that. A **single** use-after-move code for every moving position is the I4 precedent Jet should follow (§4.6). |
| **Swift** `copy` / `consume`, `borrowing` / `consuming`, `~Copyable` | [SE-0377](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0377-parameter-ownership-modifiers.md), [SE-0366](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0366-move-function.md), [SE-0390](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0390-noncopyable-structs-and-enums.md) | Copies are implicit by default. A `borrowing` or `consuming` parameter binding is "not implicitly copyable" and needs `copy x`, an operator the optimizer may still remove. For trivial types the modifiers have "no practical effect". | Explicit copying works in Swift as a per-binding opt-in, and trivial types are exempt. Jet makes it language-wide, which is stricter, and both criterion 10 and Swift's trivial-type rule argue for the plain-data exemption. "The optimizer may remove a written copy" matches D-TAKE-AUTOCOPY1's mitigation: spelling does not fix cost. |
| **Mojo** ownership and `^` | [Value lifecycle](https://mojolang.org/docs/manual/lifecycle/life/), [Ownership](https://mojolang.org/docs/manual/values/ownership/) | `Copyable` types need an explicit `.copy()`. `ImplicitlyCopyable` types (`Int`, `Bool`, `Float`: register-passable and trivial) may be copied by the compiler. The `^` transfer ends the variable. | This is the closest peer to criterion 10: explicit `.copy()` is the default and there is a narrow trivial class. Mojo's `Int` is a fixed machine word. Jet's `Int` may box (`Compiler/JetRuntime/Source/Int.jet`: the inline range is ±2^62, and a retain is an atomic compare-and-swap), so Jet correctly leaves it out of the trivial class. Mojo's `^` ending the name for every type is D-TAKE-MARK-COPY1. |
| **Hylo** (Val) | [Language tour: bindings](https://docs.hylo-lang.org/language-tour/bindings) | "Copies are explicit by default", including `Float` bindings. Using a consumed value is an error, and the compiler offers to insert copies. A scoped `@implicitcopy` directive opts out. | This is the strictest peer, and it is the only one that matches the patch's literal rule, scalars included. Hylo pays for that with an opt-out directive, which Jet deleted (D-COPIES-LINT1 → D-NO-HIDDEN-COPY1). Without an opt-out, the scalar exemption has to live in the language rule itself, which is criterion 10. |
| **Vale** | [References](https://vale.dev/guide/references) | A mutable struct has one owning reference and moves on `b = a`. Immutables and primitives can have several owners. | Again, the implicit class is primitives and immutables only, which supports a narrow plain-data exemption. |
| **C++** copy / `std::move` | [cppreference `std::move`](https://en.cppreference.com/w/cpp/utility/move), [P1144 trivially relocatable](https://wg21.link/P1144) | Copies are implicit, and `std::move` is only a cast. A moved-from object stays valid but in an unspecified state, and the compiler does not check later use. | This is the anti-model. Jet's `^^` statically ends the name and later uses are checked errors, which is strictly better. P1144 shows that "is a copy the same work as a move?" has to be a checked type property, not a size heuristic. That supports criterion 10's lowering-receipt requirement. |

**Summary:** no peer requires a written copy for register-sized trivial data without also offering an opt-out. Jet's own decisions forbid opt-outs, so criterion 10's checked move-equivalence predicate is the honest place to draw the line. The patch draws no line at all.

---

## 3. What the Patch Does (verified by reading the diff)

| Area | Change | Files |
|---|---|---|
| Share on reuse | Deleted: `SemaOwnershipShareSite`, `share_known`/`share_found` in state, fork, path and snapshot, `sema_ownership_is_share_site`, `note_share_found*`, `keep_share_found`, `share_found_add`, `sema_function_accept_share_sites` and its second-pass loop, `sema_expr_check_shared_identifier`, `CopyFact.Share` | `Ownership/Checks.jet`, `FunctionCheck.jet`, `Statements/Switches.jet`, `Expressions/Lambdas.jet`, `JetFoundation/Source/Facts/Checked.jet`, `CostFacts.jet`, `JetCodec/Source/BodyCodec.jet`, `JetCLI/Source/CLI/InspectChoices.jet` |
| View materialization | Deleted: `sema_string_view_materialize`, `sema_string_view_owning_read`, `sema_read_view_owning_read`, `sema_stmt_owning_view_init`, the returned-view materialize branch in `Returns.jet`, and the method-receiver materialize branch | `Ownership/StringViews.jet`, `Statements/Bindings.jet`, `Statements/Returns.jet`, `Expressions/*` |
| Policy plumbing | Deleted: `copies_explicit` in `Scopes`, `sema_string_view_copies_declaration`/`_marker`/`apply_copies_policy`/`push_copies_policy`, `previous_copies_policy`. `FunctionMemory.jet` now skips `PolicyKey.Copies` ("changes nothing"). The key still parses. | `Scopes.jet`, `Statements.jet`, `FunctionMemory.jet` |
| Retained copy | `sema_ownership_move_origin` computes `retained_ty` and the edit gate. `sema_ownership_report_retained_copy` emits **E0121** at the move with a label at each later use (`sema_ownership_group_reuse`). The edit is Safe and BehaviorPreserving when `facts.accepted`. | `Ownership/Checks.jet` |
| Copy types | `sema_ownership_mark_copy_move` now moves an unmarked Copy-type owned name. `note_implicit_take` admits `copyable \|\| cloneable`. A Copy-type take argument that is not the last use is E0209. | `Ownership/Checks.jet`, `Calls/Checking.jet` |
| Borrowed sources | `CopySites.jet`: the scalar, Copy and type-parameter exemptions are dropped. A returned generic read parameter is now E0120. Adds `record_stored` and `move_local`. E0120 is de-duplicated per span. | `Ownership/CopySites.jet` |
| `^^` reuse | The D-TAKE-MARK-COPY1 Safe fix changes from "remove `^^`" to "rewrite `^^x` → `x.copy()`" | `Ownership/Checks.jet` (`sema_ownership_diag_take_mark_used`) |
| Debugger eval | `sema_eval_probe_lends` lends every typed bare local through `^^`, scalars and type parameters included | `Sema/EvalProbe.jet` |
| Registry | E0120 meaning/why and E0121 meaning/why reworded. E0209 unchanged. | `Compiler/Prelude/Diagnostics.jet` |
| Proof surface | New golden `Examples/Memory/RetainedCopy.{jet,out,case}` (O0/O1/O2 via `step: built`, web via node, comptime via `#run`). New UI test `Tests/UI/Ownership/retained_copy_grouped_with_copy_fix.{jet,stderr,fixed.jet}`. Eleven UI snapshots rewritten. `ShareOnReuse` deleted. | `Examples/`, `Tests/UI/`, `Tests/Cases/Ownership/` |

---

## 4. Attacks on Every Claim

### 4.1 "Every retained owned duplication needs `.copy()`, Int included": the ratified texts conflict

- **D-TAKE-AUTOCOPY1 A:**
  - Its text says "Every retained owned duplication uses `.copy()`, including Int".
  - It rejects B (a 16-byte plain-data exemption) and C (8 bytes).
  - It accepts "some marked bit copies may really cost the same as moves" as a loss.
  - Read literally, `Bool`, `U8`, `F64` and pointers are all marked.
- **D-NO-HIDDEN-COPY1 A′**, ratified **later**:
  - It says "Unwritten copies remain only for bitwise transfers that cost exactly what a move costs, such as small integers and pointers".
  - Its listed loss says "A heap Int reuse still bumps a count", which is an *unwritten* Int reuse.
  - Its whyNot for B says "B also marks bitwise-free reuse such as every heap-capable Int, adding marks without removing work".
- **Card criterion 10** (2026-12-04, recorded as an owner instruction refining c9):
  - "Move-equivalent copies stay implicit … only for plain data … Int that may box is excluded … proven by an IR/assembly comparison receipt."
  - "The old 32-byte struct cap and Int copy classification in Ownership/Copy.jet are deleted."

The three texts give three answers:

| Value | AUTOCOPY A | A′ | c10 | The patch |
|---|---|---|---|---|
| Heap-capable `Int` | written | **unwritten** (count bump) | written | written |
| `Bool`/`U8`/`F64`/pointer | written | unwritten | unwritten (with receipt) | written |
| Two-word plain struct | written | unwritten if bitwise-equal | unwritten if receipt | written |
| `String`/list/map | written | written | written | written |

This is a **genuine conflict between two ratified texts**. This review does not choose between them. Criterion 10 records the owner's instruction, which is a hybrid of the two: A′'s bitwise exemption plus AUTOCOPY's `Int` exclusion. Neither decision record has been amended to match it.

**Owner ballot item OB-1:**
- Ratify the criterion 10 hybrid into the decision records.
- Amend D-NO-HIDDEN-COPY1 A′ so that its `Int` loss and whyNot no longer promise unwritten heap-Int reuse.
- Amend D-TAKE-AUTOCOPY1 A so that "every retained owned duplication" excludes move-equivalent plain data.
- Until this lands, the source of truth is ambiguous, which is an I3 risk: the spec, the decisions and the compiler would state three different rules.

**Consequence for this patch:** whichever way OB-1 goes on `Int`, criterion 10 is now a card criterion, and the patch contradicts it for `Bool`, `F64`, `U8`, `Char`, payload-free enums and small plain structs. Its golden (`count: 3; kept: count.copy()`) and its UI snapshot (`kept: count` → E0121) are correct only if `Int` stays marked. Its `Point{x: Int, y: Int}` cases are correct under criterion 10 only because `Point` holds `Int`. The c9 build must merge criterion 10's predicate **before** any `jet fix` sweep.

### 4.2 Fields, returns, generics, conditional arms, lambda captures

| Position | Patch behavior | Finding |
|---|---|---|
| Binding / assignment | E0121 at the move, labels at each reuse, Safe edit | Meets c9 |
| Struct field / collection element | E0121 (owned local) or E0120 (borrowed source, `record_stored`) | Meets c9 |
| Return of a read parameter | E0120 with the edit; the scalar and type-parameter exemptions are gone | Meets c9. **Generic:** a written `x.copy()` on `T` records a generic duty (`Ownership/GenericDuties.jet`), so a resource instantiation fails at the caller with E0211. The patch has no proof that this matches the baseline's implicit-copy duty. Criterion C-7. |
| Conditional arm | `sema_copy_site_check_arm` builds its **own** E0121, with no `sema_ownership_group_reuse`, no reuse labels, and a `facts.accepted` gate | Duplicate mechanism and inconsistent grouping (I8). Criterion C-5. |
| Take argument | E0209 with labels | Correct behavior, but under a different code from the same situation elsewhere (§4.6) |
| Lambda capture that runs repeatedly | E0121, with the Safe edit added when `retained_edit` | Meets c9 |
| Lambda capture at creation | `sema_ownership_mark_capture_move` still sets `copies_each_pass` for cloneable captures, and `sema_ownership_loop_move_repeats` returns early for them. Escaping-closure captures still copy at creation (spec ~2239 unchanged). | **Hidden copy remains.** The new spec text at ~2290 says otherwise. Criterion C-3. |
| Variadic rest slot / `debug` | `Calls/Checking.jet` (~2214) still `Materialize`s a borrowed or still-used name | **Hidden copy remains** (admitted). Criterion C-3. |
| `[param]` list literal of a borrowed parameter; `#Defer` read after a Copy move | Not converted (admitted) | Criterion C-3 |
| Incomplete copy facts in a loop | `sema_copy_site_move_local` sets `copies_each_pass = true` when `!facts.complete`, which suppresses the loop back-edge report | **[INFERENCE] possible I1 hole:** if lowering moves rather than copies, a later pass reads moved storage. An incomplete fact must report (with no edit), never pass silently. Criterion C-6. |

### 4.3 "Reads borrow; last-use transfers move with no mark"

`owned_name` (in `sema_ownership_mark_copy_move`) requires all of the following:
- a Local or Parameter;
- not a string view and not a place alias;
- not `sema_ownership_binding_lends`;
- `sema_ownership_unmarked_moves_name`.

So read parameters lend and are never moved. A read call still borrows: the golden's `total(xs)` passes and `xs` is read afterwards. The last-use move `grow(xs)` takes no mark. This claim holds by reading the code; it is unproven until the build runs the golden.

### 4.4 "The meaning of `^^` is preserved"

`^^x` still ends the name for every type, which is D-TAKE-MARK-COPY1. The patch **changes the Safe fix** from "remove `^^`" to "rewrite `^^x` → `x.copy()`" (edit span `mark_span.start..origin.span.end`).

Under the patch's literal rule this change is necessary, because removing the mark would leave an unwritten retained copy. But it contradicts the text of criterion 5 ("for a Copy type the error offers a safe fix that removes the mark and keeps the name") and the spec at ~2910.

Once criterion 10 lands, both rules have a home:
- **Move-equivalent type:** removing `^^` is again a legal unwritten copy, so the fix is "remove the mark" (criterion 5 literally).
- **Any other copying type** (`Int`, a large struct): the fix is "rewrite to `x.copy()`" (criterion 9).

The fix has to follow the one move-equivalence predicate. This is criterion C-4, and criterion 5's text needs one clause added. That is an orchestrator edit, not an owner ballot, because both texts are already ratified and agree once the predicate exists.

### 4.5 "Resource restrictions are preserved"

`sema_ownership_move_origin` returns no retained origin for:
- one-pass types;
- `complete && !accepted` (a refused copy);
- `materializes_view`;
- `dynamic_loan`.

These keep the plain move and E0121 with **no** copy edit. `#Linear` clears `retained_ty`. `Tests/UI/share_uncopyable_use_after_move` keeps E0121 without an edit.

The claim holds by reading the code, with one exception: the incomplete-facts case in §4.2 (C-6). `dynamic_loan` is a dead fact scheduled for deletion by criterion 12. The retained-origin test must not depend on it, or the two cutovers must land in order.

### 4.6 One grouped diagnostic per site, Safe fix-it, and the code assignment (I4)

**Grouping.** There is one diagnostic per moving site, with every later use as a label. Two weaknesses:
- `sema_ownership_group_reuse` scans every diagnostic linearly for each reuse.
- Conditional arms bypass it (§4.2).

Grouping *by type* across sites, which D-TAKE-AUTOCOPY1's migration text asks for, is not done. Criterion 9 asks only for "one grouped diagnostic per site", so per-type grouping is not blocking. It matters for `jet check` readability during the sweep.

**Fix gate: two predicates for one fix-it (I8).**
- `sema_copy_site_push` gates the edit on `facts.complete && facts.cloneable && !facts.resource`.
- Retained origins gate on `facts.accepted` (`Ownership/Copy.jet`: `accepted = complete && !resource && (copyable || cloneable)`).
- Arms gate on `facts.accepted`.

These must be one predicate (criterion C-5).

**Codes.** The registry at baseline:

| Code | Meaning (baseline) | Patch use |
|---|---|---|
| E0120 `ReadOnlyValueNotOwned` | "…non-cloneable or `copies: .Explicit` is active" | Borrowed source at an owning position; reworded correctly. **But** `fix_safety` stays `.NeedsReview` while the patch emits Safe/BehaviorPreserving edits under this code. The registry and the emitted grade disagree. |
| E0121 `UseAfterMove` | "Value used after it was given away"; `what` is "`{name}` was consumed by {consumer}, so it can't be used here"; primary span at the **use** | Also an owned name retained at a binding, field, return, element or arm; primary span at the **move**; meaning stretched to "including a name an unmarked owning position took while a later use still needs it" |
| E0209 `MoveWithoutMarker` | "A value handed over before its last use, or a move left unwritten"; primary span at the move; the fix already teaches `.copy()` or a reorder | Take arguments only |

The handoff argues for E0121 because "a later use reaches a moved name". In the new rule, though, the name **never moved**: the build fails *instead of* moving it, and the fix keeps the name live. That is exactly E0209's registered meaning, "handed over before its last use". Rust's E0382 shows the value of one code for one situation regardless of position.

**Recommendation:** make E0209 the one code for "an owning position (any of them) takes a name a later use still reads". Broaden its `what` and `why` from "take parameter" to "owning position". Return E0121 to its literal meaning: a use after a real move (`^^x`, a non-copyable value, a one-pass value), with the primary span at the use.

This needs no ballot. It is I4 consistency inside ratified rules, but the orchestrator must sign it off because it re-blesses about eleven snapshots. If E0121 is kept instead, its `what`/`why` and primary-span convention must be rewritten in the registry so that a single E0121 entry describes both shapes. The patch's current partial rewording satisfies neither option.

**Stale registry and parser text that the patch leaves behind (I4):**
- E2305 meaning: "Other read-only views entering non-view owning slots materialize by default; `copies: .Explicit` restores the refusal."
- E2305 fix: "…or remove `copies: .Explicit` / write `view.copy()`…"
- Parser E0355: "read-only views copy at owning destinations by default; the policy only restores explicit-copy syntax", and "use `explicit_units` or `copies: .Explicit`".
- E0122 `ExplicitCopiesUnparsable`: describes a policy that no longer does anything.

There is also a **new E2305 → E0120 shift**. `Tests/UI/string_view_outlives_owner.stderr` (changed in the worker tree after the first diff snapshot) now reports `return d` of a local's slice as E0120 rather than E2305. The Safe fix `d.copy()` is right, but the user loses the "outlives its owner" explanation, and the spec now states two codes for handing back a slice. Criterion C-8 decides this deliberately.

**Stale comments in the patch:** the `retained_ty` field, `sema_ownership_check_loop_move_backedge` and `Literals.jet` all say "(E0120)" where the code emits E0121.

### 4.7 Delivery, build and proof claims

| Claim | Finding |
|---|---|
| "Patch: `git diff --binary`, new files via `git add -N`" | **False as a method.** The worker tree has two staged deletions (`Examples/Memory/Shared/ShareOnReuse.{jet,out}`) and one staged rename (`locked.jet` → `retained.jet`). `git diff --binary` fails `git apply --check` on the baseline: `error: Tests/Cases/Ownership/InspectChoicesShowsCopies.fixture/retained.jet: No such file or directory`. `git diff --binary HEAD` passes. Without the deletion, the `ShareOnReuse` golden would also stay live and fail. |
| `BodyCodec` tags "hand-renumbered 0–3" | Must be regenerated by `jet Compiler/Toolchain/BodyCodec/Main.jet --write` and compared byte-for-byte. Cached body packets from older builds become undecodable: tag 4 is clamped to `Explicit` by `get_tag(…, 4, 0)`. Cache invalidation must be proven (C-10). |
| Snapshots "hand-derived" | All eleven rewritten `.stderr` files, the new UI test, the `inspect_choices` case and the golden `.out` are unverified until a build. |
| "copy_ratchet counts should drop" | **False.** See §6.4. |
| EvalProbe "every bare local is lent" | This changes `jet debug` evaluation lowering for scalars and type parameters, and no proof touches it (C-9). |
| `explain --cost` on `Examples/Apps/Programs/Ownership.jet` | The `#Allow(Jet.HiddenCopyInLoop, …)` was dropped. The handoff asks whether L2511 fires on written copies; that is unproven (C-11). |

---

## 5. Gaps as Proposed Card Criteria

Each item is phrased for `tower card criteria 7062 --add`. Proof commands assume a built compiler at the merged head.

| ID | Criterion | Proof |
|---|---|---|
| C-1 | **One rule with criterion 10.** The c9 retained-copy check uses the one move-equivalence predicate from criterion 10 as its only exemption. No second classifier exists, and the 32-byte cap and the `Int`-copyable class are deleted. `RetainedCopy` shows an unwritten `Bool`/`F64`/small-struct reuse beside a written `.copy()` for `Int`, `String` and an over-bound struct. | `jet test Compiler --profile golden --filter Memory/RetainedCopy`; `jet test Compiler --profile ui --filter Ownership/retained_copy_grouped_with_copy_fix` |
| C-2 | **One code per meaning.** Every owning position (binding, assignment, field, element, result, arm, capture, take argument) that takes a name a later use still reads reports the same code, with the primary span at the move, a label at each later use, and the Safe `.copy()` edit. The registry `meaning`/`what`/`why`/`fix_safety` of that code, of E0121 and of E0120 describe exactly what is emitted. E2305, E0355 and E0122 lose the materialize/policy text. | `jet test Compiler --profile ui --filter 'retained_copy\|use_after_move\|copies_explicit\|share_'`; `git grep -n 'materialize by default\|copies: .Explicit. restores\|copy at owning destinations by default' Compiler/Prelude Compiler/JetParser` finds nothing |
| C-3 | **No hidden retained copy remains.** Lambda captures (creation and repeated runs), variadic rest slots and `debug`, `[param]` list literals of a borrowed parameter, and `#Defer` reads after a move are each a move, a borrow, or a written `.copy()` with the Safe edit. `copies_each_pass` and `CopyFact.Materialize` have no producer left for an unwritten copy that is not move-equivalent. | One UI snapshot per position under `Tests/UI/Ownership/retained_copy_*`; `jet test Compiler --profile ui --filter Ownership/retained_copy`; `git grep -n 'copies_each_pass = true\|CopyFact.Materialize' Compiler/JetSema/Source` lists only move-equivalent producers |
| C-4 | **`^^` fix follows the predicate.** A reuse after `^^x` offers "remove the mark" for a move-equivalent type and "rewrite to `x.copy()`" for any other copying type. Both are Safe, and criterion 5's text is amended to say so. | New UI snapshots `Tests/UI/Ownership/take_mark_reused_move_equivalent` (`Bool`) and `take_mark_reused_int` (`Int`), each with a `.fixed.jet`; `jet test Compiler --profile ui --filter Ownership/take_mark_reused` |
| C-5 | **One fix gate, one grouping path.** Retained origins, borrowed copy sites and conditional arms share a single edit predicate and `sema_ownership_group_reuse`. An arm-retained copy shows reuse labels like any other site. | `jet test Compiler --profile ui --filter Ownership/retained_copy_arm` |
| C-6 | **Incomplete facts never pass silently.** A move of a name whose copy facts are incomplete reports at the loop back edge or later use, with no edit, instead of setting `copies_each_pass`. | A UI snapshot with a nominal the check cannot resolve, moved in a loop; `jet test Compiler --profile ui --filter Ownership/retained_copy_incomplete` |
| C-7 | **Generic copy duty unchanged.** `fn<T>(x: T) -> T { x.copy() }`, called with a resource type, reports E0211 at the call exactly as the baseline's implicit generic copy did. Without `.copy()` the body is E0120 with the Safe edit. | `jet test Compiler --profile ui --filter Ownership/retained_copy_generic` |
| C-8 | **E2305 vs E0120 for a returned local slice is one decided code.** Either E2305 keeps "outlives its owner" with the `.copy()` edit, or E0120 carries that reason. The spec names one code. | `jet test Compiler --profile ui --filter string_view_outlives_owner` |
| C-9 | **Debugger eval unchanged for scalars.** Evaluation of a scalar local, a type-parameter local and a struct local answers the same value as before and does not end the local. | New `#Test`s in `Compiler/JetSema/Tests/EvalProbe.jet`; `jet test Compiler/JetSema/Tests/EvalProbe.jet` |
| C-10 | **Body packets regenerate.** The `BodyCodec` tag change is generated, and a stale cached packet is rebuilt, not mis-decoded. | `jet Compiler/Toolchain/BodyCodec/Main.jet --write && git diff --exit-code Compiler/JetCodec/Source/BodyCodec.jet`; build twice with a populated `.jet/cache` and diff the outputs |
| C-11 | **The cost view names written copies.** `jet explain --cost Examples/Apps/Programs/Ownership.jet` reports the loop's written `.copy()` with its tier label, and L2511 does not fire on it. | `jet test Compiler --profile golden --filter Apps/Programs/Ownership` plus a cost-view case |
| C-12 | **Grouping cost is bounded.** `sema_ownership_group_reuse` indexes by site instead of scanning every diagnostic for each reuse. A body with 2,000 reuses of one name checks in time linear in the number of uses. | A scaled `#Test` (500 vs 2,000 reuses, ratio bound) in `Compiler/JetSema/Tests/`, run alone with `jet test <that file>` |

---

## 6. Binding Cutover List

### 6.1 Deletions (same batch; I8, greenfield)

- Everything in §3 rows 1–3 (done by the patch).
- `PolicyKey.Copies` and the `#Policy(copies: …)` parse path (`JetParser/Source/Parser/Declarations/Policies.jet`). Today it is a silent no-op, a dead mechanism that tells users it does something. Delete it together with:
  - its skip in `FunctionMemory.jet`;
  - E0122 `ExplicitCopiesUnparsable`;
  - the E0355 `copies` branches;
  - `jet fmt --explicit-copies` (`FormatMarks.jet`, `JET_CLI_FMT_EXPLICIT_COPIES_POLICY` in `Host.jet`);
  - `jet audit copies` (`Compiler/JetCLI/Source/CLI/AuditCopies.jet`), whose site list now comes from errors that cannot exist in a program that compiles;
  - package-manifest `copies:` policy (`Jetpack/PackageModel`).

  This overlaps #7061 c11. Land it together with this batch or strictly before the sweep.
- 72 files reference `copies: .Explicit`. Each fixture either drops the line or is deleted:
  - the `Tests/UI/copies_explicit_*` family is renamed by what it now proves;
  - `Tests/Cases/Copies/audit_p31_p33.case` and `implicit_copy_site_list.case` are deleted with `jet audit copies`;
  - `Examples/Memory/ZeroCopyParser.jet` and `Examples/Memory/Views/StringView.jet` have their comments rewritten.
- The `dynamic_loan` fact (card criterion 12) must not be read by `sema_ownership_move_origin` once it is deleted.

### 6.2 Registry rewording (`Compiler/Prelude/Diagnostics.jet`)

- Change the C-2 code assignment, and fix `fix_safety` on E0120 to match the Safe edits it carries.
- E2305 meaning and fix lose "materialize by default" / "remove `copies: .Explicit`".
- Parser E0355 loses its `copies` hints.
- E0122 is deleted.
- Remove the stale "(E0120)" comments in `Ownership/Checks.jet` and `Literals.jet`.

### 6.3 Snapshot re-bless (only after the build, never by hand)

- Golden: `Memory/RetainedCopy`, `Memory/CopyVerb`, `Apps/Programs/Ownership`.
- UI: `retained_copy_*`, `use_after_move`, `copies_explicit_*` (renamed), `share_*`, `core_string_view_reuse_after_json`, `string_view_outlives_owner`, `MemorySemantics/erased_memory_policy_and_bounds_facts_do_not_escape_2`, plus every snapshot `jet test Compiler --profile ui` reports changed.
- Cases: `Ownership/inspect_choices_shows_copies`.
- Each re-blessed diff is reviewed against the §4.6 code decision before commit.

### 6.4 `jet fix` sweep, idempotence and the `copy_ratchet` guard

**Sweep scope:** every package folder under `Compiler/`, `Core/`, `Tests/`, `Examples/`, `Jetpack/` and `Tools/`. `jet fix <target>` takes a file or one package folder, so it is one invocation per package entry. It runs **after** C-1 lands, so no move-equivalent value gains a mark.

**Bootstrap order:**
1. Build the new compiler with the old one.
2. Sweep with the new compiler.
3. Rebuild the compiler with itself from the swept sources.
4. Prove the fixpoint: the stage-2 compiler built from swept sources checks the swept tree with zero E0120, E0121 and E0209 retained-copy errors.

**Idempotence proof:**
1. A second pass of `jet fix --dry-run --json <pkg>` over every package reports zero edits.
2. `git status --porcelain` is unchanged by the second pass.
3. No public `^^` parameter became a borrow, and no edit touched a signature: `git diff <sweep-base> -- '*.jet' | grep '^[-+].*: fn('` is empty except for intentional renames.

**`copy_ratchet` needs an orchestrator ruling. This is blocking.** `Tests/Guards/copy_ratchet.jet` holds two ledgers:
- `ceilings.tsv` covers written `.copy()` calls.
- `implicit.tsv` covers the E0120 sites `jet audit copies` lists.

Each file must match its row exactly, and "either count only shrinks". The handoff's "counts should drop" is wrong:
- The sweep **adds** written `.copy()` calls, so written ceilings must rise.
- The shares being replaced were never in `implicit.tsv`, because the audit lists only E0120 view and read-parameter sites, not E0121 shares. So the rise is not even covered by a matching drop in that ledger.
- After §6.1, `jet audit copies` is gone, and the implicit ledger has nothing to count.

The ruling should be: retire `implicit.tsv` and its test together with `jet audit copies`, and restate the guard as follows.
1. **The ceilings rebase once, in the sweep commit.** For every file, the new written count may rise only by that file's sweep edits: (new ≤ old written + sweep `.copy()` edits in that file). The `jet fix --json` edit list is the receipt.
2. **From then on, the ceilings only shrink.**

Raising the ceilings without that receipt is forbidden.

---

## 7. Verdict

**DO NOT LAND AS WRITTEN.** The mechanism and its deletions are sound and should be kept. The patch lands only as one batch that clears every blocking reason:

1. **B-1 (rule):** criterion 10's move-equivalence predicate is merged first (C-1), and the `^^` fix follows it (C-4). Owner ballot OB-1 amends D-NO-HIDDEN-COPY1 A′ and D-TAKE-AUTOCOPY1 A so that the ratified texts agree with criterion 10. This review does not pick between them.
2. **B-2 (delivery):** the patch is regenerated as `git diff --binary HEAD`, including the staged ShareOnReuse deletion and the `retained.jet` rename, and `git apply --check` passes on the baseline.
3. **B-3 (unbuilt):** the compiler is built, `BodyCodec` is regenerated (C-10), and every snapshot is re-blessed from real output (§6.3).
4. **B-4 (I4):** the code assignment is unified (C-2), and the stale E2305/E0355/E0122 text and the `#Policy(copies:)` key are removed in the same batch (§6.1, §6.2).
5. **B-5 (scope truth):** the remaining hidden copies (C-3) are closed. Until then, criterion 9 cannot be marked met and the spec text must not claim they are gone.
6. **B-6 (safety):** the incomplete-facts suppression (C-6) is proven not to let a moved value be read.
7. **B-7 (guard):** the orchestrator rules on the `copy_ratchet` rebase (§6.4) before the sweep commit.

Once those hold, criterion 9 is met by `jet test Compiler --profile golden --filter Memory/RetainedCopy` passing on O0, O1, O2, web and comptime, and by the C-1, C-2 and C-3 UI snapshots.
