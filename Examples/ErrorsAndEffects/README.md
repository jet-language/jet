# ErrorsAndEffects

Failures and how they travel, effects and authority, and contracts.

Run a lesson from the repository root, for example `jet run Examples/ErrorsAndEffects/<Lesson>.jet`. Each lesson's expected output sits beside it as `<Lesson>.out`.

## Contracts

- [DeepChecksTree](Contracts/DeepChecksTree/) — Deep checks on loaded search trees: a valid snapshot passes its `#On(.Deep)` checks and a corrupt one fails them, and the checks run only where `--deep-checks` selects them, by package or function, at every optimize level.
- [InlineContracts](Contracts/InlineContracts.jet) — Checked `#Inline` contracts.
- [PostBreach](Contracts/PostBreach.jet) — A broken `#Ensures` stops in its function, the same on every tier.
- [PreBreach](Contracts/PreBreach.jet) — A broken `#Requires` stops at the call, the same on every tier.
- [PrePost](Contracts/PrePost.jet) — `#Requires`/`#Ensures` function contracts.

## Debugging

- [Dbg](Debugging/Dbg.jet) — `debug(value)` returns its value unchanged and writes one stderr line with the file, line, expression text, and Debug form.

## Effects

- [AuditedGateLadder](Effects/AuditedGateLadder.jet) — All audited escapes use the same policy ladder.
- [AuthorityAllowFlag](Effects/AuthorityAllowFlag.jet) — Application authority, command-line acknowledgment: this file has no package block, so a plain run names the environment and clock reads it makes.
- [AuthorityDenied](Effects/AuthorityDenied.jet) — Application authority, a written deny: a deny wins over every grant, including `-A`.
- [AuthorityDenyFlag](Effects/AuthorityDenyFlag.jet) — Application authority, command-line denial: its golden runs it as `jet run -A --deny Env authority_deny_flag.jet` (expected/effects/authority_deny_flag.case).
- [AuthorityDesignatedPath](Effects/AuthorityDesignatedPath.jet) — Application authority, a path typed on the command line: `input` is a `Path`, so the path a run types for it is designated, and reading it is granted by argument.
- [AuthorityPackageGrant](Effects/AuthorityPackageGrant.jet) — Application authority, written grant: a leading package block adds rights under `authority`.
- [AuthorityPartial](Effects/AuthorityPartial.jet) — Application authority, partial declaration: the written row lists Env, but the program also reads the clock.
- [AuthorityUndeclared](Effects/AuthorityUndeclared.jet) — Application authority, no declaration: a file with no package block may use every effect nothing denies.
- [CapabilitySigils](Effects/CapabilitySigils.jet) — Access sigils: the access marker rides the type — `^T` write, `^^T` move/take — and the call site mirrors it.
- [DependencyUpgrade](Effects/DependencyUpgrade/) — A dependency upgrade that does more: the package writes no effect rows, `.jet/lock` records each dependency's row, and `jet build --locked` refuses an upgrade that reads files, naming the call path.
- [Determinism](Effects/Determinism.jet)
- [EffectAuthority](Effects/EffectAuthority.jet) — `#FX(…) { … }` restricts a block to a fixed authority set: only those listed may be used inside, directly or through any call it reaches.
- [EffectDeclarations](Effects/EffectDeclarations.jet)
- [EffectGrant](Effects/EffectGrant.jet)
- [EffectHigherOrder](Effects/EffectHigherOrder.jet) — Effects flow through higher-order calls.
- [EffectLeaves](Effects/EffectLeaves.jet) — Every file operation names one leaf of `FS` by what it does to kept data: `FS.Read`, `FS.Add` or `FS.Replace`, with `#Repeatable` on the overwrites.
- [EffectLevers](Effects/EffectLevers.jet) — Expert effect levers.
- [EffectProhibition](Effects/EffectProhibition.jet) — effect prohibition -[!E]>.
- [EffectProviderTraits](Effects/EffectProviderTraits.jet) — `#Effect` provider traits unite service operations and effect rows, letting `#Context` swap implementations, discharge effects to `-[]>`, or substitute handler effects with LIFO restoration.
- [EffectRowLayers](Effects/EffectRowLayers.jet) — Every layer that bounds effects, in one program.
- [Effects](Effects/Effects.jet) — Effect system: every function carries an inferred effect set — the ambient powers its body reaches.
- [EffectSpellings](Effects/EffectSpellings.jet) — One effect list, three spellings: the package's `authority:` row, `#FX(...)` (with `#FX()` as the empty cap), and the arrow row, beside the `State`, `Context.Read` and ambient rows.
- [EffectTraitBound](Effects/EffectTraitBound.jet) — A trait method may declare an effect upper bound.
- [EffectTree](Effects/EffectTree.jet) — The ten effect names (`Net`, `FS`, `DB`, …) are tree ROOTS.
- [FFIBridge](Effects/FFIBridge.jet) — `FFI` is the one root for foreign calls and a kind of `Raw`: a granted C call runs, and `-[!Raw]>` keeps a function to Jet code.
- [FileScope](Effects/FileScope.jet)
- [FileScopeLinks](Effects/FileScopeLinks.jet) — A file scope refuses every link below its root by default; `links: .InsideRoot` follows a link only while its target stays below the root, and a scope made with `links: .Follow` refuses every call.
- [GenericRow](Effects/GenericRow.jet) — A generic type's row belongs to each instance: what `Traced` does through its type parameter is charged to the caller that writes `Traced<Parser>`.
- [LibraryEffect](Effects/LibraryEffect.jet) — A library effect written as a type: `SQL` implements `Effect`, and the `#FX(…)` above it names the kernel effects a row that names `SQL` may do.
- [MethodReceivers](Effects/MethodReceivers.jet) — Method receivers — ^self (write), ^^self (consume), self (read).
- [ModuleCap](Effects/ModuleCap.jet) — A module cap: `#FX(…)` on a module bounds every function inside it, the function-row rule applied to a whole module; a deterministic offline module denies `Net`, `FS`, `Exec`, `Time` and `Rand`.
- [PackageEffectKinds](Effects/PackageEffectKinds.jet) — A package effect is a kind of an open effect: `Audit` names `Log` as its parent, a caller that denies `Log` denies `Audit`, and a row naming `Audit` allows no other kind of `Log`.
- [Pure](Effects/Pure.jet)
- [ScopedEffects](Effects/ScopedEffects.jet) — An effect argument names a scope: `-[FS.Read("ScopedEffects.jet")]>` reads that one file, a folder scope covers the files below it, and a scoped denial refuses only its folder.
- [SelfMutation](Effects/SelfMutation.jet) — Self-mutation in `^self` methods.
- [ServiceEffectProviders](Effects/ServiceEffectProviders.jet) — Unified Core service `#Effect` provider traits (`Time`, `FS`, `Env`, `DB`): one name across effect rows, calls, and `#Context`, per-operation leaf bounds, pure fake discharge, read-only narrowing wrappers, and `default:` host fallback.
- [Linear](Effects/Linear.jet) — Linear (must-consume) values.
- [SmartContext](Effects/SmartContext.jet) — Smart Context — `#Context(field: value) { … }`.
- [Taint](Effects/Taint.jet) — External values carry origin facts until a typed decode or an explicit #Scrub gate clears them.
- [TraitCap](Effects/TraitCap.jet) — A trait cap and a method bound together: `#FX(…)` above a trait bounds every implementation of its methods, and a row on one method narrows it further.
- [TypeCap](Effects/TypeCap.jet) — A type cap: `#FX(…)` on a struct or enum bounds every method of the type, in its body or in an `impl` block apart from it.

## Errors

- [AmbientErr](Errors/AmbientErr.jet)
- [CallbackFailurePassthrough](Errors/CallbackFailurePassthrough.jet) — A function passes a callback's failure through to its caller with a failure-type parameter.
- [ConvertedErrMessage](Errors/ConvertedErrMessage.jet) — After a declared `impl Err.From(T)`, the `??` fallback's ambient `err` is the converted default Err.
- [CoreErrorConversion](Errors/CoreErrorConversion.jet) — The standard library declares the conversion for its own error family.
- [DefaultErrEdge](Errors/DefaultErrEdge.jet) — An unhandled default Err is rendered at the program edge through the shared Prelude report.
- [DefaultErrorConversion](Errors/DefaultErrorConversion.jet) — One declared conversion rail can target the default Err.
- [DefaultErrValue](Errors/DefaultErrValue.jet) — Err is both the default error type and its constructor.
- [ErrorContext](Errors/ErrorContext.jet) — Automatic `?`-propagation trail (dev builds) + lazy `?` notes.
- [Errors](Errors/Errors.jet)
- [FailureMarks](Errors/FailureMarks.jet) — Explicit `!` failure marks on propagating calls, `call()!.member`, `call()!.method()`, `call()!(note)`, `loop!`, and local `!!` handling.
- [FallbackChain](Errors/FallbackChain.jet) — `a ??
- [FallibleArmTables](Errors/FallibleArmTables.jet) — A decision table is the value of a fallible function.
- [FallibleRun](Errors/FallibleRun.jet) — Optional success and typed failure use prefix roles.
- [FatalExit](Errors/FatalExit.jet) — A `-> Never` helper is a complete non-returning contract.
- [FrameBreadcrumbs](Errors/FrameBreadcrumbs.jet) — `#Frame(text) { … }` pushes one task-inherited breadcrumb frame that errors, structured log lines, trace spans, and `jet perf` samples inside all carry.
- [InferredFailureUnion](Errors/InferredFailureUnion.jet) — No function here writes a failure contract.
- [MustUse](Errors/MustUse.jet) — `#MustUse` on types, functions, and methods.
- [OrErr](Errors/OrErr.jet) — `?T` and `T !E` are two views of one outcome carrier.
- [OutcomeThreeState](Errors/OutcomeThreeState.jet) — A `User?
- [Panic](Errors/Panic.jet)
- [PartialAndNotes](Errors/PartialAndNotes.jet) — The middle states of the one outcome carrier.
- [PropagationJourney](Errors/PropagationJourney.jet) — A failure that propagates automatically reports where it started (`failed here`) and every call it passed through on the way out, origin first.
- [QqControl](Errors/QqControl.jet) — `??
- [RadixParse](Errors/RadixParse.jet) — `Int.from_radix(text, base)` is the explicit-base sibling of `Int.parse`: both return `Int ParseError!`, so bad digits or a base outside 2..=36 reach the…
- [RecoveryBranches](Errors/RecoveryBranches.jet) — A `!!` recovery is a branch: as a value its route gives the success type or leaves, as a statement line it runs for its effect; a failing format selector takes a call's marks.
- [ResultTable](Errors/ResultTable.jet) — A result's outcomes are handled by the ordinary pattern table, `if value == { … }`, with one arm per case; a one-line table separates its arms with commas.
- [Transact](Errors/Transact.jet)
- [TransientRetry](Errors/TransientRetry.jet) — `Transient` names the failures worth retrying; `#Retry` from `core.retry` calls the marked code again only while its failure is transient.
- [TwoAudienceErrors](Errors/TwoAudienceErrors.jet) — Two-audience errors via `Display` / `Debug`: callers receive `public()` while operators receive `detail()` with full diagnostics and cause chains across `Err`, Core errors, CLI, job reports, and MCP tool results.
- [TypedErrorFamilies](Errors/TypedErrorFamilies.jet)
- [UnionErrorContract](Errors/UnionErrorContract.jet) — A whole-union error contract `T (E1 | E2)!` lets one callable fail with any listed error domain.
- [UnitFailureContract](Errors/UnitFailureContract.jet)

## Failures

- [CatchAllOpenUnion](Failures/CatchAllOpenUnion.jet) — A catch-all `.Err(error)` arm over an open failure union binds `error` as an `Err`.
- [MintedDisplay](Failures/MintedDisplay.jet) — The error type minted from a function's own `Err(.Case(…))` cases shows with `{error}`.
- [MintedLeaveRun](Failures/MintedLeaveRun.jet) — Typed and minted failures with text reach the default `Err` without a declared conversion, and the report names the conversion.
