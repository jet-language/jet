# Basics

Values, output, loops, branches and functions: the shortest path through Jet.

Run a lesson from the repository root, for example `jet run Examples/Basics/<Lesson>.jet`. Each lesson's expected output sits beside it as `<Lesson>.out`.

## Lessons

- [BodyRules](BodyRules.jet) — a result follows the one arrow, named bodies use braces, a body's last expression is its value, and `return` exits early.
- [Branches](Branches.jet) — Ordered decisions with Jet's pattern-arm table.
- [ChainedComparison](ChainedComparison.jet) — A same-direction relational chain reads like the range guard it is — `0 <= sev < 10` means "sev is between 0 and 10", not two separate comparisons the…
- [ChangeableNames](ChangeableNames.jet) — `^count: 0` makes a name you will change, and `place.in_place()` is a write window into the place itself.
- [Compound](Compound.jet)
- [ComprehensionForms](ComprehensionForms.jet)
- [EvaluationOrder](EvaluationOrder.jet) — Read a number before changing it and keep the old text with an explicit copy.
- [DefaultRefs](DefaultRefs.jet) — A default may reference an earlier parameter.
- [DispatchHole](DispatchHole.jet) — A `<>` in an `if` header is its hole.
- [FencedNames](FencedNames.jet) — `<: … :>` repeats its whole statement once per entry without creating a list.
- [FirstHour](FirstHour.jet) — First-hour tour: one small command-line tool that also builds as a native binary.
- [FirstHourExpert](FirstHourExpert.jet) — Expert variant of FirstHour.jet.
- [FizzBuzz](FizzBuzz.jet)
- [FlowBindingAlgebra](FlowBindingAlgebra.jet) — A pattern test that binds names is a condition: its names flow into the branch the test makes true.
- [Hello](Hello.jet) — Your first program: `run: fn` is the explicit entry.
- [IfExpression](IfExpression.jet) — `if` as a value: ordered arm tables, distributed comparison markers and one-line branches.
- [IfUniversal](IfUniversal.jet) — `if` is the one branching keyword.
- [InterpDebugLabel](InterpDebugLabel.jet) — Trailing `=` reprints the expression text, then " = ", then the value.
- [JumpUnwindOrder](JumpUnwindOrder.jet) — A jump may leave an unwinding block (`#Transact`, `#Task(.Group)`, `#Context`, `#Frame`): every scope it leaves runs its cleanup, innermost first, before control moves, a transaction left by a jump rolls back, and a context or frame left by a jump is popped.
- [LabeledLoops](LabeledLoops.jet) — a loop can carry a compile-time name, `break(name)` and `skip(name)` target it from inside a nested loop.
- [LoopForms](LoopForms.jet) — the shapes of the single `loop` keyword.
- [LoopSkip](LoopSkip.jet) — `skip`, `skip(name)`, `?? skip` and `!! skip` start a loop's next pass; `next` is an ordinary name.
- [LoopPatternTest](LoopPatternTest.jet) — A pattern test in a `loop` condition binds its names for each pass, as in an `if` condition: `loop cur == .Val(c) { … }` runs once per `Val` and stops at the first `None`.
- [MethodChain](MethodChain.jet) — A broken dot-chain keeps one step per line, each freely commented.
- [ModuleVariables](ModuleVariables.jet) — A file-scope `^name: …` is a module variable any function reads, writes and edits in place; the main task owns it.
- [MultilineString](MultilineString.jet) — `"""…"""` spans many lines.
- [NeverIsNotLifted](NeverIsNotLifted.jet) — A branch that leaves (`return`, `skip`, `break`) has type `Never`.
- [Numbers](Numbers.jet)
- [Onboarding](Onboarding/) — First-hour lesson 3: the `run.jet` that `jet new` creates, edited to read a typed `#CLI` argument.
- [PatternMatching](PatternMatching.jet)
- [Pipes](Pipes.jet) — A pipe runs one step per line; inside a `|>` step, `<>` is the value of the line above.
- [PreludeFiles](PreludeFiles.jet) — `read_file`, `write_file` and `file_exists` need no `use` line, and their file effects are part of their signatures; a random draw lives in `core.math.random`.
- [PrintLines](PrintLines.jet) — Builtin `print` is variadic; each argument writes its own line.
- [RecordBodies](RecordBodies.jet) — A body written as fields builds the record: a function's, a lambda's, a `#run` block's and an arm's.
- [ScriptRun](ScriptRun.jet) — A file with `run: fn` runs that body; its module declarations are available to every function in the file.
- [ScriptStatements](ScriptStatements.jet) — A file of top-level statements just runs them in order; the names they bind are locals of that entry.
- [SplitJoin](SplitJoin.jet) — Splitting a text and joining the pieces again replaces every separator with the joiner, keeping empty pieces at the start, between two separators and at the…
- [StackedMarkerLists](StackedMarkerLists.jet) — A `#[A, B]` marker list is the same markers written one after another, in order, at every marker slot.
- [StringAppend](StringAppend.jet) — `text += piece` appends to a String place: a local, a struct field, a field reached through a list element, or a `^String` parameter.
- [StructCallWord](StructCallWord.jet) — Calls in record fields preserve fixed-width bits, not exact-Int pointer tags.
- [StructConstants](StructConstants.jet) — Module-scope `:` constants can hold struct, enum, and list literal data.
- [Through](Through.jet) — `#Through` before an arm runs the next arm's body after its own, so cases that share a tail write it once.
- [Tuples](Tuples.jet)
- [ValueDispatch](ValueDispatch.jet) — Choosing one branch from many: multi-arm `if`.
- [ValueLoopSearch](ValueLoopSearch.jet) — A search loop states what exhaustion means.
- [Values](Values.jet) — Values and types.
- [ValueTailLoops](ValueTailLoops.jet) — The final line of a value-expected function is in value position, so a finite source loop with `->` there is a collecting loop too, exactly as in `names:…

## Functions

- [Callbacks](Functions/Callbacks.jet)
- [ClosureCaptureWrites](Functions/ClosureCaptureWrites.jet)
- [Closures](Functions/Closures.jet)
- [FunctionValueLabels](Functions/FunctionValueLabels.jet) — A function read as a value keeps its labels and defaults.
- [Functions](Functions/Functions.jet) — Functions are defined with `fn` and called by name.
- [LambdaInference](Functions/LambdaInference.jet) — A lambda parameter's type may be omitted where the expected type already fixes it.
- [LambdaInterface](Functions/LambdaInterface.jet) — Lambdas write parameters and an optional effect row only.
- [MemberNamespaces](Functions/MemberNamespaces.jet) — Fields and methods have separate namespaces.
- [NamedArgs](Functions/NamedArgs.jet) — Argument labels and parameter contracts.
- [NeverReturn](Functions/NeverReturn.jet)
- [ReturnedFunctionCall](Functions/ReturnedFunctionCall.jet) — A returned function value is called with plain parentheses, whether it is first bound or invoked directly.
- [RootCalls](Functions/RootCalls.jet) — One marked receiver supports both call spellings.
- [StructAsFn](Functions/StructAsFn.jet) — Parentheses call functions and lambdas only.
- [TrailingBlock](Functions/TrailingBlock.jet) — Pass a multiline code block as a function argument with `fn() { … }`.
- [VariadicsSpread](Functions/VariadicsSpread.jet) — Variadic parameters, call spread, and list spread.
- [WrapMarkerInferredFailure](Functions/WrapMarkerInferredFailure.jet) — A wrap marker over a function whose `Err!` is inferred hands the body's failure through the wrap's own failure type.
- [WrapMarkerSites](Functions/WrapMarkerSites.jet) — A wrap marker on a function keeps its defaults, `apply` stacks on a wrapped value, and a marked value, value block or block statement runs inside the wrap.
- [WrapMarkers](Functions/WrapMarkers.jet) — A marker's `wrap` member runs around every call of the function it marks, and `apply(Marker(args), f)` wraps a function value.
