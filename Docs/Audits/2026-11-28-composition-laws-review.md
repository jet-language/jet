# Composition laws build: brace-only bodies and group exits — pre-build review

Date: 2026-11-28. Card: #7049 (criteria c2, c4, c11). Status: review written
before the build commits; its cutover list (§5) is binding on the build.

## Verdict

**Build both.** The brace-only `if`/`loop` body (Law 1) and the outcome-driven
group exit (Law 8, G8.2) each replace a special case with one rule that the
strongest peers already ship. Neither needs a shim:

- `if`/`loop` bodies are `{ … }` only. Arms (`pattern -> value`), the multi-way
  `if { c -> v, else -> w }` table and signatures keep `->`: an arm maps a
  pattern to a value, and a signature arrow is a type arrow, so neither is a
  body.
- A collecting loop is written inside the container it fills:
  `[loop x in xs { item }]`, `Set{loop x in xs { item }}`,
  `[K: V]{loop x in xs { k: v }}`. The loop's value is no longer decided by an
  arrow.
- A task group reads the outcome of its own block exit. A failure or a stop
  cancels the unfinished children, joins them, then the exit goes on; a
  fallthrough, `return`, `break` or `skip` joins them without cancelling.
  `g.cancel()` cancels the children of a named group on purpose.

## 1. Sources read this session

- `Docs/Spec/composition-laws.md` (Laws 1–9, gaps G1.1–G9.1).
- `Docs/Spec/spec.md` collecting loops (~L962) and the task group and `#Task`
  marker sections (~L5453–5494).
- `Compiler/JetParser/Source/Parser/ExpressionForms/Loops.jet` and
  `State.jet` (loop bodies, the collect slot), `Compiler/JetFoundation/Data/Syntax/Spellings.jet`.
- `Compiler/JetRuntime/Source/TaskGroup.jet` (`task_group_close`,
  `task_group_cancel_children`, the 96-byte group layout) and
  `Scheduler.jet` (stop status words: 1 cancel, 2 deadline, 3–5 panic, trap,
  exit).
- `Compiler/JetIR/Source/BuildExpr.jet` (`ir_task_group`, `ir_return`,
  `ir_try_failure`), `BuildTransact.jet` (`ir_return_slot`, `ir_tx_unwind`,
  `ir_shield`).
- `Compiler/JetSema/Source/Sema/Ownership/TaskGroups.jet`
  (`sema_taskgroup_check_group_method`, the task-control methods) and
  `Statements/Assignments.jet` (the sealed-body jump checks, E0509/E0515/E0519).
- `Core/Tasks/Tasks.jet` `SupervisedGroup.cancel`.
- `Docs/Audits/2026-11-27-unified-defer-marker-review.md` §5 (one outcome law
  per scope kind).

## 2. Strongest existing solutions

| Peer | Body syntax | Group exit |
|---|---|---|
| Rust | `if`/`while`/`for` bodies are always braced blocks; there is no arrow body. Labelled blocks and `break 'label value`. | `tokio::task::JoinSet` aborts every task on drop, on every exit. |
| Swift | `if`/`for` bodies are always braced. | `withThrowingTaskGroup`: a throw out of the body cancels the remaining children and awaits them; a normal return awaits them. `group.cancelAll()` cancels on purpose. |
| Python | Comprehensions write the container around the loop: `[f(x) for x in xs]`, `{k: v for …}`. | `asyncio.TaskGroup`: an exception in the body or a child cancels the rest; a normal exit waits. |
| Trio | — | A nursery cancels its children when an exception leaves it, waits on a normal exit, and `nursery.cancel_scope.cancel()` cancels on purpose. |
| Kotlin | — | `coroutineScope`: a failure cancels the scope's children; a normal exit waits; `scope.cancel()` cancels on purpose. |
| Go | `if`/`for` bodies are always braced. | `errgroup.WithContext` cancels the context on the first error; `Wait` waits. |
| Zig | Braced bodies, labelled blocks. | `errdefer` runs only on an error return: cleanup reads the exit outcome. |

Two lessons carry over. Every mainstream language with a C-family block syntax
braces its conditional and loop bodies, and none needs a second body form. The
structured-concurrency peers (Swift, Python, Trio, Kotlin, Go) all reach the
same group law: a failure cancels, a normal exit waits, and an explicit
`cancel` exists for the deliberate case. JoinSet's abort-on-drop is the
outlier, and it is the one Jet ratified against.

## 3. Attacks on Law 1 (brace-only bodies, collecting wrappers)

- **A1: "One-line guards get longer."** `if x < 0 -> return` becomes
  `if x < 0 { return }`: two characters. The arrow form was a second spelling
  of the same body (I8) and it collided with arm arrows: `if x == { .A -> … }`
  and `if c -> v` used one token for two jobs. Verdict: accept the cost.
- **A2: "Arms should lose `->` too."** An arm is a pattern-to-value map, not a
  body; Rust, Swift and Kotlin all keep an arm separator. Arms, `else ->`
  inside a table and the multi-way `if { c -> v, else -> w }` keep `->`.
- **A3: "A collecting loop needs a marker of its own."** The container wrapper
  says what is built (`[…]`, `Set{…}`, `[K: V]{…}`), as Python comprehensions
  do, so a loop body in statement position never yields by accident. A
  labelled loop inside a wrapper keeps its label (`outer: loop`) and
  `break(outer)` stays distinct from `break (value)`.
- **A4: "Migration is not mechanical."** The `brace-body1` migration plan
  rewrites every `->` body and every yielding loop through the parser, so
  the rewrite is exact. The parser keeps reading a `->` body only to report
  E0450 (`Jet.ArrowControlBody`) with a fix that writes the braces.

## 4. Attacks on Law 8 / G8.2 (group exits)

- **B1: "Cancel on every exit, as JoinSet does."** An early `return` that
  already has its answer would throw away children whose effects the program
  relies on (writes, sends). The ratified law waits on ordinary exits. A
  program that wants the JoinSet behaviour writes `g.cancel()` before the
  exit.
- **B2: "Wait on every exit, as the old close did."** A failure leaving the
  group would then sit behind every sleeping child before it reaches its
  handler. Every structured-concurrency peer cancels here.
- **B3: "Which outcome does a group read?"** Its own block exit, as cleanup
  does (`2026-11-27-unified-defer-marker-review.md` §5): a failure caught
  inside the group (`!!`) is an ok exit; a labelled `break` across two groups
  leaves each one ok; a group inside `#Transact` left by `return` waits even
  though the transaction rolls back.
- **B4: "What is a failure exit?"** A `return` whose value is a failure on
  the function's own `E!` rail, whether written `return Err(e)` or propagated
  by `!`, and every stop: panic, trap, cancellation, deadline, exit. An
  absent `?` on the Optional rail returns `None` as a value: it is an ok exit.
  The test runs on the rail's tag at the return, so `return r` of a held
  failure value on that rail is a failure exit too.
- **B5: "Nested groups cancel in what order?"** Each group's close runs where
  its handle drops, innermost first, so a failure crossing two groups cancels
  and joins the inner group's children before the outer group's.
- **B6: "`#Shield`."** A shielded opener does not receive the cancel of the
  task around it, so a group inside `#Shield` left by fallthrough waits for
  its children; the held cancel is delivered when the shield ends.
- **B7: "`g.cancel()` and late children."** `g.cancel()` cancels every
  unfinished child, including those a helper added through a `Group`
  parameter, and a child spawned into the group afterwards starts canceled,
  as `SupervisedGroup.cancel` stops further restarts.

## 5. Binding cutover list

1. `Compiler/Migrations/BraceBody1.jet`: the `brace-body1` plan, registered in
   `Spellings.jet` `LANGUAGE_REWRITES`; run over Compiler, Core, Jetpack,
   Examples, Tests, Tools, Docs and README, then removed from no root.
2. Parser: `->` after an `if`, `else` or `loop` head reports E0450
   (`Jet.ArrowControlBody`) with a brace fix; the collecting wrappers parse
   through the collect slot. No legacy acceptance path remains.
3. Diagnostics: E0450 registered (what/why/fix) with
   `Tests/UI/arrow_control_body.{jet,stderr,fixed.jet}`.
4. Formatter: prints braces for every `if`/`loop` body and the wrappers.
5. Registry rows: `Spellings.jet` collecting-loop row
   (`[loop x in xs { item }] / Head{loop x in xs { item }}`).
6. `Docs/Spec/syntax-decisions.md` log entry; `spec.md` and
   `composition-laws.md` text.
7. Editor grammars regenerated by `jet self devtools grammars`.
8. Snapshots re-blessed only where the arrow spelling changed.
9. Runtime: the group state gains an exit-outcome word; `task_group_close`
   cancels on that word or on any pending stop; `Group.cancel` sets it and
   cancels the unfinished children; a child registered after it starts
   canceled. New C exports registered in `RuntimeCExports.jet`.
10. IR: a `return` on a failing `E!` rail inside open groups marks each of
    them failed before the drops run.
11. Sema: `g.cancel()` is the only `Group` method; any other stays E0102.
12. Goldens on O0/O1/O2 with a sleeping child: raised failure, propagated
    failure, caught failure, early `return`, labelled `break` across two
    groups, nested failure order, `g.cancel()` with a helper child, `#Shield`.
13. Spec: the group section states the exit law; composition-laws G8.2
    records it as live.
