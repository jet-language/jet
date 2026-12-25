# Metaprogramming

Compile-time code, reflection, generics, derives, attributes and build facts.

Run a lesson from the repository root, for example `jet run Examples/Metaprogramming/<Lesson>.jet`. Each lesson's expected output sits beside it as `<Lesson>.out`.

## Attributes

- [DeclaredTextBlock](Attributes/DeclaredTextBlock.jet) — The library rule owns checking; Jet owns the braces.
- [DSLBlocks](Attributes/DSLBlocks.jet) — SQL and HTML blocks are fixed stdlib syntax islands.
- [MaturityTags](Attributes/MaturityTags.jet) — Maturity is doc-only `#Meta` data.
- [MetaAttribute](Attributes/MetaAttribute.jet)
- [StatementAttributes](Attributes/StatementAttributes.jet)

## BuildTime

- [BuildContribution](BuildTime/BuildContribution/)
- [BuildEntryDiscovery](BuildTime/BuildEntryDiscovery/) — The package build entry lives in tools/build_entry.jet, not beside this run entry.
- [BuildWriteGenerated](BuildTime/BuildWriteGenerated/) — `write_generated` (stock off) writes the sources `build: fn` generates to `.jet/generated/<package>/` for inspection: jet build…
- [CodegenControls](BuildTime/CodegenControls.jet) — Each marker expresses one independent intent.
- [CompilerAPI](BuildTime/CompilerAPI/) — The read-only compiler value API runs in the build entry and feeds the normal generated-source path.
- [CompilerAPIPackage](BuildTime/CompilerAPIPackage/)
- [GenerateWithSettings](BuildTime/GenerateWithSettings/) — A package that declares settings generates a module in `build: fn` and lists it among the executable's sources, as a package without settings does.
- [HostAndTargetFacts](BuildTime/HostAndTargetFacts.jet) — `#build.host.*` names the machine running the build and `#build.target.*` the machine the build is for.
- [ProgrammableBuild](BuildTime/ProgrammableBuild/)
- [TwoTargets](BuildTime/TwoTargets/) — One `build: fn` builds this source twice: `two_targets` for the machine running the build and `two_targets_page` for the web, through a toolchain for the web's triple.
- [UserBuildHelper](BuildTime/UserBuildHelper/) — The root build hands its `Build` to a helper from a user package, which builds this executable the way core.build's own methods would.

## Comptime

- [AssetDirs](Comptime/AssetDirs.jet) — `#Dir("Assets")` reads the folder beside this file while the program builds and makes it a value: a field for each file, its `Asset`: a name, and bytes the program finds wherever it is started from.
- [BuildFactPrecedence](Comptime/BuildFactPrecedence.jet) — Every build fact follows one source-scope and layer law.
- [BuildStamp](Comptime/BuildStamp.jet) — Provenance is a locked build input, not a wall-clock read.
- [ComptimeIf](Comptime/ComptimeIf.jet) — `#if` selects a branch at compile time.
- [ComptimeParse](Comptime/ComptimeParse.jet) — Comptime Result/Option evaluation.
- [ComptimeTable](Comptime/ComptimeTable.jet)
- [ComptimeTiers](Comptime/ComptimeTiers.jet) — Comptime effect tiers.
- [ComptimeUse](Comptime/ComptimeUse/) — `#run use` imports a module for compile-time code only: its names work in a `#run { … }` block, a `#run fn` body, a comptime argument and a…
- [ComputedConstants](Comptime/ComputedConstants.jet) — Declaration constants use the ordinary comptime evaluator.
- [ConstantUseSites](Comptime/ConstantUseSites/) — An immutable module constant with a known value is copied into each place that reads it: a number, text, or a small record becomes a literal at the use…
- [Embed](Comptime/Embed.jet) — `embed_file` bakes a file's contents into the binary at compile time — the file is never opened at runtime.
- [Find](Comptime/Find.jet) — `find(glob)` expands a build-time glob, sorts the relative file paths, and records each matched file hash for reproducible builds.
- [FoldConstants](Comptime/FoldConstants.jet) — `:` asks for build-time evaluation as an optimization; `#run` forces it.
- [FrozenMap](Comptime/FrozenMap.jet) — A Map constant is frozen at build time like a List constant: its entries sit in static data in key order, and every read borrows them instead of building…
- [ModuleValues](Comptime/ModuleValues.jet) — A module-level `NAME: expr` is computed while building and stored in the program like a literal, the same value on every tier.
- [Phase](Comptime/Phase.jet) — `#phase` reads the `Phase` of the compiled copy: `Preparation` inside `#run` code and `Runtime` in the program, on every tier.
- [PhaseContract](Comptime/PhaseContract/) — `#phase` tells preparation, the build entry and the running program apart, one helper reads a different phase in each compiled copy, and a prepared record keeps the phase it was made in.
- [PrepBlock](Comptime/PrepBlock.jet) — `#run { … }` is the explicit shared-preparation block.
- [PrepFn](Comptime/PrepFn.jet) — `#run fn` marks a literal hook, a method that runs while building to turn a written number into a value.
- [PrepLoop](Comptime/PrepLoop.jet) — `#loop` repeats declarations while building.
- [RungSpellings](Comptime/RungSpellings.jet)
- [SiteValues](Comptime/SiteValues.jet) — `#here` is the `SourceLocation` where it is written, so `#here.line` and `#here.file` are its line and file; `#build` and `#phase` are compiler values, so a local named `build` or `phase` is an ordinary binding beside them.
- [StaticConstant](Comptime/StaticConstant.jet) — `#Static` gives a compile-time constant a stable address.
- [TableNominalPayloads](Comptime/TableNominalPayloads.jet) — A literal `@` table may hold enum payloads that are themselves user enums, structs, lists or optionals.

## Derives

- [AutoDerivePolicy](Derives/AutoDerivePolicy/) — Auto-derive policy: A struct or enum derives its structural traits by default.
- [FieldTypes](Derives/FieldTypes.jet) — A reflected record names its type `type`, a Type: a derive reads `field.type.name`, and so does `T.reflect()`; its `identity` names a declared type by its module.
- [MarkerDerives](Derives/MarkerDerives.jet)
- [SerdeDerive](Derives/SerdeDerive.jet)
- [TraitDerive](Derives/TraitDerive.jet) — A trait's derive: `impl Describe.Derive` holds the template that `#Describe` expands for each marked type, and the template writes that type's `Describe` impl.
- [UserDerive](Derives/UserDerive.jet) — a user-authored provider written as a marker template, plus `target.reflect()` Demonstrates: marker template bodies are checked Jet items with typed holes.

## Generics

- [GenericConstructorInference](Generics/GenericConstructorInference.jet) — Constructor inputs or an expected type may hide generic receiver arguments only when they determine one concrete type.
- [GenericTypes](Generics/GenericTypes.jet)
- [ResultParameterInference](Generics/ResultParameterInference.jet) — A generic function's result may use a type parameter that only the callback fixes: `map_list<T, U>` learns `U` from what the lambda returns.
- [ScalarGenerics](Generics/ScalarGenerics.jet)
- [TypedAST](Generics/TypedAST.jet) — Typed expression AST: the evaluator's result type follows the node type.
- [TypeTables](Generics/TypeTables.jet) — A generic function branches on its type parameter with an ordinary `if` table.
- [TypeFunctions/ParameterizedTraits](Generics/TypeFunctions/ParameterizedTraits.jet) — A trait takes type parameters, `Holds: trait<T>`, and each use such as `Holds<Int>` names the trait made with that type.
- [TypeFunctions/StaticSelf](Generics/TypeFunctions/StaticSelf.jet) — Through a bound, `T.zero()` calls a trait's static method returning `Self` on whichever type the build fills `T` with.
- [TypeFunctions/TypeParameters](Generics/TypeFunctions/TypeParameters.jet) — A type parameter makes a declaration a recipe built once per type it is used at.
- [TypeFunctions/TypeRecipes](Generics/TypeFunctions/TypeRecipes.jet) — A type recipe, `Storage<T, N: Int>: Store #run { … }`, picks the type each use gets from the types and numbers it is given.

## Reflection

- [CallableCatalog](Reflection/CallableCatalog/) — Functions and methods reflect one typed signature: parameters with their defaults, the written and the solved effect rows, and a closure's captures, each read as a field with no string parsing.
- [CallerLocation](Reflection/CallerLocation.jet) — Code-site facts (D-JAI-SITE1): a parameter whose default is `#caller` receives the place of each call that leaves it out, and `#here` is the place where it is written.
- [CommentsAndDocs](Reflection/CommentsAndDocs/) — Comments, documentation and marker arguments stay apart: each declaration's reflection lists its `///` documentation, a module's ModuleInfo lists every comment in its file, and a `//` inside a marker argument stays text.
- [ConsoleRegistry](Reflection/ConsoleRegistry/) — A command registry derived from metadata.
- [DeclarationFacts](Reflection/DeclarationFacts/) — Every declaration has a typed reflection record: `definitions()` gives each one's DeclarationKind, path and scope, and the path finds its TypeInfo, FunctionInfo, MethodInfo, TraitInfo or ConstantInfo.
- [EntityBuckets](Reflection/EntityBuckets/) — An engine-style library derives entity storage from its own marker's uses: marking a struct `#Engine.Entity` is the only edit that gives it a place in the count and the sorted names, a `Rows<T>` bucket in `World` and a spawn function that default-builds it. `LaserShot` is written by `#Armory`, not by hand, and joins the same way.
- [FactPlane](Reflection/FactPlane.jet) — One folded program reads the registered build fact plane.
- [FactQuery](Reflection/FactQuery.jet) — One fact query, two readers: `compiler.query` reads the schema store while the program builds, and `jet inspect facts` renders the same call with the same rows on every tier; a store with nothing to read answers with its MetadataError.
- [FactReads](Reflection/FactReads.jet) — Every compiler-held plane uses one typed `@` read.
- [FactSigil](Reflection/FactSigil.jet) — The fact sigil: compiler facts carry `$`.
- [FieldFacts](Reflection/FieldFacts/) — A field's type, default and offset read the same at every rung: a marker body that adds a method to another type, a marker that adds a method to the type it marks, a comptime constant, ordinary code through `Rock.reflect()` and fn build each print one line per field of `Rock`.
- [GeneratingMarker](Reflection/GeneratingMarker.jet) — A marker that writes code types its template `-[Meta.Generate]>`, the row of `Marker.expand`.
- [GenericTypeValues](Reflection/GenericTypeValues.jet) — Type values in generic code: inside a generic body `Type{V}` names the type each instance fills `V` with.
- [LayoutFacts](Reflection/LayoutFacts.jet) — Focused layout facts and full reflection share one typed model; a struct or enum without `#Layout` reports the bytes the compiler chose for it on this target, with guarantee `none`: `jet inspect shapes` prints the same numbers, and a later compiler may place the type otherwise.
- [MarkerSites](Reflection/MarkerSites.jet) — A marker's `expand` body runs at every site its `sites` names.
- [MarkerUses](Reflection/MarkerUses.jet) — `M.reflect().uses` lists every use of marker struct `M` in the program: each use's typed marker value, then the site that carries it. The list folds to a constant after checking, so the route table and the entity count below cost nothing at run time.
- [MarkerViews](Reflection/MarkerViews.jet) — `T.reflect()` in comptime is the declared type's TypeInfo.
- [OutcomeCases](Reflection/OutcomeCases.jet) — Outcome values reflect their built-in cases.
- [PackageSettings](Reflection/PackageSettings/) — `b.program.packages()` lists the built package's settings: each one's type as written, its default, the value this build selected, and every writer of the value with its kind and where it is written.
- [ReadOnlyLint](Reflection/ReadOnlyLint.jet) — A read-only lint is a marker whose `expand` row is `-[]>`: it reads the marked type and may warn, but writes no code.
- [Reflect](Reflection/Reflect.jet) — Aggregate reflection and the typed `@` reader consume the same registered fact carriers.
- [ReflectNested](Reflection/ReflectNested.jet) — `reflect.of(x)` reflects a nested value all the way down: a struct field's `Value` lists that struct's own fields.
- [ReflectPaths](Reflection/ReflectPaths.jet) — A reflected type's `path` is its canonical path, the one the name ledger gives it: the module path, then each inline module, then the name.
- [ReflectValue](Reflection/ReflectValue.jet) — `reflect.of(x)` — the runtime reflection floor.
- [ReflectedInspector](Reflection/ReflectedInspector/) — An entity editor driven by field metadata: inspector, edits, undo, and versioned text files.
- [ReflectionRungs](Reflection/ReflectionRungs/) — Every rung reads a declaration the same way: a marker body, a marker that adds a method to the type it marks, a comptime constant and fn build each read the type's name, kind, identity, module, field and marker counts, and the typed `marker(Label)` argument, and each prints the same line.
- [TypeFacts](Reflection/TypeFacts/) — A TypeInfo lists the associated constants its traits give, with their values; the generic bindings of a type named with its arguments; and, for a number type, its signedness and width in bits.
- [TypeTokens](Reflection/TypeTokens.jet) — A running program holds a `Type` as one opaque word.
- [TypeValues](Reflection/TypeValues.jet) — Type values: a type name is a value of type `Type` wherever a `Type` is expected.
- [UserRuleBody](Reflection/UserRuleBody.jet) — A source rule with a body adds an ordinary method.
