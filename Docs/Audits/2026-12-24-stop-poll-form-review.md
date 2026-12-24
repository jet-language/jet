# Stop polls in the IR: keyed call or an op of their own

Date: 2026-12-24
Card: #7073, criterion c1
Checkout read: `dev` at `a9bdd8288a6`, the JetIR, JetWeb, JetEval and JetCLI sources
Basis: static reading; the counts are `grep` counts at this checkout. The compile time of either form was not measured.

## Verdict

**Keep the keyed call.** A stop poll is a call: it has one body per module, it takes a stack slot for its answer, and it enters a runtime routine that can park the task or deliver a stop. An op would name it better, but the leaf function would still have to exist, so the IR would hold the same fact twice. An op also turns the safe default of a pass that doesn't know polls into an unsafe one.

So c2 (delete the keys) does not apply.

## What a poll is today

- Three keys: `jet_ir_stop_poll#asm` after a call, `jet_ir_stop_trap#asm` after an operation whose slow path can publish a stop, and `jet_ir_stop_turn#asm` at a loop's turn or a recursive body's entry (`IR.jet:275-287`).
- The three differ in two things only, each written once: the routine they enter (`stop_routine`) and the attention bits they take (`stop_attention`), both in `IR.jet`.
- `Build.jet` `stop_poll2` makes the leaf, once per module and key. The body is the selector's: `X64Select.jet` `x64_stop_poll` for x86-64, `Web/Leaf.jet` for web.
- In the IR a poll is `Call` with no argument and a Bool result, followed by an `If` on it. The dumps print the leaf's name, so the kind is already readable: `jet_ir_stop_turn`.

## The two forms

| Question | Keyed call (today) | `Poll` op with a kind |
|---|---|---|
| A pass that doesn't know polls | Sees an opaque call: it may read, write, stop or park. All of that is true, so the pass only gains less. | Sees an op it has no arm for. Where the match has an `else` arm, the op falls into it unread; if that arm means "no effect", the poll can be moved, merged or dropped. A dropped or hoisted poll is a loop that can't be canceled. |
| Who has to change | Nobody | 62 JetIR source files name `.Call`. Each has to be read and told whether a poll belongs there, and the same for the web selector and the evaluator. |
| The leaf function | Needed | Still needed: even where the x86-64 selector writes a poll's tests in place, the slow path calls the leaf (`X64Select.jet:4177-4215`), and web has a body for it too. The module then has an op and a function for one meaning. |
| Register and slot rules | The call rules, with the poll's smaller clobber set named in two functions of `X64Alloc.jet` | The same two exceptions, moved to an op |
| Operands | Checked as a call's | Lint needs a new rule for the kind |
| Telling a poll apart | One comparison, by id or by text | One comparison, by op |
| Speed of the program | The same code | The same code |

The strongest argument for the op is the card's own: a meaning the IR has no word for, found again by text. It is right that the word is missing from the op list. But it is there in the callee, and the callee is where the IR keeps the meaning of every other compiler-made leaf (`STACK_MARK_KEY`, the unique and copy helpers).

A second argument for the op is weaker than it looks: "a pass that forgets the check treats a poll as an opaque call". That is the default we want.

It holds with one exception. The leaf is marked `asm` though it has no template, so a pass that places templates must leave polls out, or it places an empty one and the poll is gone. Four sites test for that today, marked **T** below, and `Web/Select.jet:628` does through `is_poll`. It is the only group where forgetting is wrong rather than slow, and a change of the op list isn't needed to mend it: `x64_asm_inlinable` can refuse a leaf with no template, once, for the x86-64 ones.

## Every site that compares the key's text

"Under the op" says what the site would become; under the verdict each stays as it is.

| Site | What it asks | Under the op |
|---|---|---|
| `IR.jet` `stop_key`, `stop_name2` | is this one of the three | deleted |
| `IR.jet` `stop_routine`, `stop_attention` | which routine, which bits | take the kind |
| `Build.jet` `stop_poll2` (:7976) | the leaf's name | stays, by kind |
| `EvalLink.jet:233` | the evaluator's stub for the leaf | stays: the leaf is a function |
| `EvalPlace.jet:33` | the leaf doesn't bar a call from evaluation | stays: the leaf is a function |
| `KeptChecks.jet:100` | reports a kept poll | reads the op |
| `Opt.jet:433` | a table by function id for `OptLicm.jet` | deleted, the pass reads the op |
| `OptAccumulate.jet:363` | a poll and its `If` | reads the op |
| `OptSimplify.jet:1426` **T** | a template other than a poll | loses its exception |
| `OptStops.jet:257, 258` | which kind, for removing polls | reads the kind |
| `OptStops.jet:1222, 1232` | a poll, or a poll or turn, and its `If` | reads the kind |
| `OptStops.jet:1317` | which functions have a body | stays: the leaf is a function |
| `OptUnique.jet:126, 197` | a turn and its `If` | reads the kind |
| `VerifyOwn.jet:4153` | a table by function id: a poll after a call | reads the kind |
| `X64Alloc.jet:136` | the poll's smaller clobber set | reads the kind |
| `X64Alloc.jet:146` **T** | a template other than a poll | loses its exception |
| `X64Alloc.jet:582` | through `x64_is_poll`: the weight of the calls a value lives across leaves polls out | reads the op |
| `X64Module.jet:695, 2871` | which functions the patcher leaves alone | stays: the leaf is a function |
| `X64Select.jet:471` | through `x64_is_poll`: a poll keeps the live registers itself, so the caller saves none around it. Forgotten, both would save them: slower, not wrong | reads the op |
| `X64Select.jet:760, 3944` **T** | a template other than a poll | loses its exception |
| `X64Select.jet:4306` | a body that reports a stop in `edx`; `asm` one line above already answers it | stays: the leaf is a function |
| `X64Select.jet:5298, 5299` | writes the leaf's body | stays: the leaf is a function |
| `X64Select.jet:8660` | is function `id` a poll | deleted |
| `Web/Select.jet:67`, asked at :73, :128 and :628 **T** | is function `id` a poll: it isn't a leaf to skip, it gets the poll's body, it has no template | :67 and :628 deleted; :73 and :128 stay: the leaf is a function |
| `JetCLI` `Perf/SourceSampling.jet:2386` | a sample's symbol starts with `jet_ir_stop_`: shown as "stop poll" | stays: the leaf is a function, and a sample knows only its symbol |

The rows that end in "the leaf is a function" would stay under the op as well: they ask about the leaf, which an op doesn't remove.

The card counted 15 sites on 30 November at `1a13f2a37a6`. Since then most passes look the three ids up once and compare integers: `EntryOwned`, `DropEarly`, `IncrementalX64`, `Opt`, `OptInline`, `OptLocalBox`, `OptRange`, `OptReduce`, `OptStops`, `TailCalls`, `X64Module`, `X64Select`, `Web/Module` and `IR/Native`. Those sites ask by id and read no text per instruction.

## What stays open

- The **T** sites and the repeated look-up of three ids are clutter, not faults. Neither changes a program. They are worth mending when one of those files is worked on, not as work of their own.
- The cost of the text comparisons that remain per instruction (`X64Alloc.jet:136`, `X64Select.jet:3944`) is not measured. If a profile of a cold build ever shows them, a table by function id, as in `VerifyOwn.jet` and `Opt.jet`, removes them without an op.
- What would change the verdict: a second instruction that only some passes may treat as a call, or a poll written in place at every site, so that no leaf is left.
