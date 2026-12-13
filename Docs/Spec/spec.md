# Jet language specification

This specification defines Jet's source syntax and durable language contracts. It
is for people writing Jet, reviewing a language change, or implementing another
execution tier. It describes the contract and its reasons; it is not a feature
inventory or a progress log.

[Ratified syntax decisions](syntax-decisions.md) are the rationale and decision
record for this contract; this document states each rule without its decision
history. The canonical lexical ledger is the
[syntax registry](../../Compiler/JetFoundation/Data/Syntax/): its
`LEXICAL_LEDGER`, with `KEYWORD_NAMES` and `TYPE_NAMES` in
[`Source/Syntax/Spellings.jet`](../../Compiler/JetFoundation/Source/Syntax/Spellings.jet),
is the one list of keywords, sigils, and type names, and
[`Tests/Guards/decisions.jet`](../../Tests/Guards/decisions.jet) checks that the ratified decision
surface and ledger agree. The parser and semantic checker are the executable
language rules; the implementation is in
[`Compiler/JetParser`](../../Compiler/JetParser/) and
[`Compiler/JetSema`](../../Compiler/JetSema/). The Prelude's Jet declarations are
under [`Compiler/Prelude`](../../Compiler/Prelude/) and
the core library under [`Core/`](../../Core/). This document states the
contract, not where it is implemented.

The [`Examples/`](../../Examples/) tree is the executable form of the examples in
this document. Prefer a feature example under `Examples/` when checking
a claim. If this document disagrees with a checked example or with the parser,
sema, or Prelude source, the executable truth wins and the prose must be fixed.
Run `jet check` on a feature file, or `jet run` when the claim has runtime
behavior. `jet eval <code|file.jet>` runs Jet code or a file and shows its
value; add `--json` for JSON output. Vocabulary is defined in [Jet
vocabulary](vocabulary.md).

## Contents

**Language core:** [Lexical structure](#lexical-structure) · [Core grammar](#core-grammar) · [Values, expressions, and calls](#values-expressions-and-calls) · [Branching, results, and loops](#branching-results-and-loops) · [Compile-time names and staged syntax](#compile-time-names-and-staged-syntax) · [Data types and methods](#data-types-and-methods) · [Fixed-size lists](#fixed-size-lists) · [Closures and function values](#closures-and-function-values) · [Errors as values](#errors-as-values) · [Physical dimensions](#physical-dimensions)

**Ownership, effects, and safety:** [Ownership and borrowing](#ownership-and-borrowing) · [Access sigils](#access-sigils) · [Boundary crossings](#boundary-crossings) · [Effect system](#effect-system) · [Constant-time values](Reference/constant-time.md) · [Expert memory tier](#expert-memory-tier) · [Defined behavior](#defined-behavior)

**Programs and modules:** [Imports and visibility](#imports-and-visibility) · [Composable configuration modules](#composable-configuration-modules) · [Concurrency](#concurrency) · [Core library](#core-library) · [Foreign-function interfaces](#foreign-function-interfaces) · [Browser effects and web values](#browser-effects-and-web-values) · [Terminal direct input](#terminal-direct-input) · [Typed program input and outputs](#typed-program-input-and-outputs) · [Inline package context](#inline-package-context) · [Inline script dependencies](#inline-script-dependencies) · [Editions and compatibility](#editions-and-compatibility)

**Tools and packages:** [Tools and packages](#tools-and-packages) · [Formatting and tests](Reference/formatting-and-tests.md) · [Builds and language tools](Reference/build-and-language-tools.md) · [Interactive and semantic tools](Reference/interactive-tools.md) · [Packages and programmable builds](Reference/packages-and-builds.md)

**Scope:** [Deliberately absent](#deliberately-absent)

## Lexical structure

<!-- BEGIN GENERATED IDENTIFIER RULE: jet Tools/Agent/UnicodeTables.jet -->
- Source is UTF-8. An identifier is a name in any script: `_` or a letter, then letters, combining marks and digits (Unicode 17.0.0's `XID_Start` and `XID_Continue` by UAX #31); invisible characters (`Default_Ignorable_Code_Point`) are never part of a name, while the math starts `∂` `∇` `∞` `𝛁` `𝛛` `𝛻` `𝜕` `𝜵` `𝝏` `𝝯` `𝞉` `𝞩` `𝟃` and the math continues `²` `³` `¹` `⁰` `⁴`–`⁾` `₀`–`₎` are; a name is stored in one normal form (NFC), so both typings of `é` are one name, and two names in one package that only look alike are the tidy error `Jet.LookAlikeName`. The lexer and the casing check read one generated table, `Compiler/JetFoundation/Source/Names/IdentifierChars.jet`; this rule, the lexical ledger's row for names and the editor grammars' name classes are written from it.
<!-- END GENERATED IDENTIFIER RULE -->
- Identifiers are stored in Unicode NFC at lex time (so NFC and NFD spellings
  of one name resolve to the same binding), while string and comment bytes are
  never normalized; `jet fmt` normalizes identifiers to NFC without altering
  strings or comments. Two distinct names in one package with the same UTS #39
  confusable skeleton, a non-ASCII name resembling a keyword, or a single name
  mixing incompatible scripts emit the `L0307` (`Jet.LookAlikeName`) tidy error.
- Source files use the `.jet` extension. `jet run`, `jet build`,
  `jet check`, and `jet eval` accept a file path without the suffix and try the
  corresponding `.jet` path when the literal path does not exist. `jet eval` also
  accepts an expression directly. If neither path exists, the original spelling
  is retained for the file-not-found diagnostic.
- Jet's closed artifact suffix family is `.jetmap` (source maps), `.jetnb`
  (notebooks), `.jetproof` (proof evidence), `.jettrace` (performance traces),
  `.jetreplay` (game-input replays), and `.jetproof-replay` (proof replays).
  Consumers reject a different family member by artifact kind; no other suffix
  is a compatibility alias.
- A line comment starts with `//` and ends at the line ending. A block comment
  starts with `/*` and ends with the matching `*/`; block comments nest. An
  unbalanced block comment is E0002.
- A single-line string uses `"..."`. Its only escapes are `\n`, `\t`, `\"`,
  and `\\`; another escape is E0001. Interpolation uses `{expr}`. A format
  selector `{value:Name}` or `{value:Name(args)}` calls method `name` (the
  selector in snake case) of trait `NameFormat` in scope at the string, with
  the value as receiver and the arguments after it: Core's
  `{value:Fixed(2)}`, `{value:Grouped(2)}`, `{value:Hex(4)}` and their siblings
  are `FixedFormat`, `GroupedFormat` and `HexFormat` in `core.text.fmt`, and a
  package declaring `ColorFormat` gets `{value:Color}` with no compiler change.
  `{value:Debug}`, `{value:Pretty}`, `{value:Pad(n)}`, `{value:PadLeft(n)}` and
  `{value:Unit(name|bare)}` keep their own meanings. A selector whose trait is
  not in scope is E0914; arguments the method does not take, or a type the
  value does not implement the trait for, are E0112. A selector argument is an
  `Int` literal, a quoted text, or any expression, such as
  `{name:Pad(width)}`; an `Int` parameter given another type is E0112. A
  computed argument runs after the value, and a negative number acts as zero;
  an integer literal stays a constant. `{{` and `}}` produce literal braces; an unmatched
  brace is E0001.
- A run of N backticks opens a raw ordinary `String`; the next maximal run of
  exactly N backticks closes it. Other runs remain text. Raw text has no
  escapes or interpolation, preserves line-ending bytes, and removes one edge
  space from each end only when the raw text contains a non-space character
 .
- A triple-quoted string, `"""…"""`, may span lines and has the ordinary
  escape and interpolation rules. The newline immediately after the opening
  delimiter and the newline immediately before the closing delimiter are
  removed. The closing delimiter's indentation is removed from every line. When
  an interpolation hole sits on a line that still has leading horizontal
  whitespace (spaces or tabs) after that dedent, every non-empty line after the
  first in the interpolated value is prefixed with that line's leading
  whitespace — including mid-line holes, which use the line's leading
  indentation rather than the hole's column. Empty lines (blank lines and a
  trailing empty line after a final newline) receive no indentation prefix so
  no trailing whitespace is added; single-quoted strings, raw backtick strings,
  and DSL heads (`SQL`, `HTML`, `Sh`) do not rewrite interpolated
  lines (see `Examples/Basics/MultilineInterpolationIndent.jet` and
  `Examples/Basics/MultilineInterpolationIndent.out`). An unterminated
  triple-quoted string is E0002.
- A DSL head, such as `SQL{select {table}}`, is a nominal typed value whose
  type implements `DSL`. Its body is written directly between the braces,
  never in quotes: the body is raw text for that type's grammar, so
  backslashes and quotes stay literal, `{expr}` is a hole, and `{{`/`}}` write
  a literal brace. Braces in the body must balance, or the type's
  `scan_end(source, start)` finds the body's end. Plain strings retain the
  four-entry escape table.
- `SQL{…}`, `HTML{…}`, and `Sh{…}` keep each hole a value. In `Sh`, literal
  words become argv items and each hole becomes one argv item; no word
  splitting, glob expansion, or shell parsing is applied to a hole. In `HTML`,
  a hole typed `HTML` composes as markup, and any other hole is escaped for
  where it sits: in text `&`, `<` and `>`; inside an attribute value its
  quotes as well, and inside an unquoted value its whitespace, `=` and
  backtick too. Converting a runtime `String` to a DSL type is E0149; the
  audited `Sh.raw(text)` operation is the escape hatch. A bare string never
  silently changes into one of these types. Jet has no string prefixes: a name written against quoted
  text, such as `sql"…"`, `html"…"` or `sh"…"`, is E0003, and those three
  name their `SQL{…}`, `HTML{…}` or `Sh{…}` head.
- A DSL type is any nominal with one `DSL` impl. Its
  `parse: fn(raw: String) -[]> DSLParseResult<Shape, Slot>` receives the
  literal's raw body, holes included as written, and runs before the program
  runs. It returns `DSLParseResult{shape, holes, tokens, errors}`: `shape`
  (`Shape?`) is what it learned, embedded as constant data; `holes` lists one
  `DSLHoleSpec{span, slot}` per hole, the byte span of the hole's expression
  in the body and the kind of position it sits in; `tokens` are
  `DSLToken{span, kind, modifiers}` semantic tokens for editors; and
  `errors` are `DSLError{span, message, why, fix, code}`. `Shape` defaults to
  `[String]`, `Slot` to `DSLSlot` and `Hole` to `String`.
  `DSLSpan.split_holes` splits a body into its parts and hole spans for
  parsers that only need the text between holes. Every `DSLError` reports at
  the byte its span starts at in the body, with the error's message, `why`
  and `fix`, under its `code` when that names a registered diagnostic (an
  empty `why` then reads that row's) and as E2712 otherwise; a `Grammar{…}`
  literal reports each fault under its kind's code (E2716–E2725). Every
  refused literal reports in one build. A type may
  declare `grammar: fn() -[]> Grammar?` instead of `parse`; a type needs one
  of the two. A `distinct String` type's literal is the joined text, with
  each hole passed through `encode_hole(value, slot)`; the joined text is not
  parsed again. Any other DSL type binds `Hole: T` and declares
  `build: fn(shape: Shape, holes: [Hole]) -[]> Owner`, which keeps its holes
  as values: `Owner{a {x} b}` is `Owner.build(shape,
  [Owner.encode_hole(x, slot)])` with the shape and slot `parse` returned for
  `a {x} b`, so `build` never parses again at run time. A literal in code
  that runs while building (a module value, a `#run` operand) builds its holes
  the same way, from values known while building. For a
  type without `build` (a `distinct String`), `Owner.from(text)` runs `parse(text)` at run time
  and returns `Owner String!`, failing with the first error's message (a
  `parse` that itself fails stops the program at the call), and
  `Owner.raw(text)` skips `parse` and is E0387 outside `#Unsafe`. A literal
  adds no failure route to the function it is in: a failure of
  `encode_hole` or `build` stops the program at the literal, as a rejected
  run-time check does. A type that declares
  `accepts: fn(slot: Slot, hole: Type) -[]> String?` judges each hole of
  every literal before the program runs, given the slot the hole
  sits in and its type's Type; a reason it gives is E2715 at the hole, and
  a type without `accepts` accepts every hole. A `DSL` method whose
  signature does not match the trait is E0907, and a missing required method
  is E0906 (Examples/Text/DSL/DSLBoundHoles.jet,
  Examples/Text/DSL/UnifiedDSL.jet).
- A grammar literal `Name: Grammar{…}` (with `Grammar` resolved to
  `core.grammar.Grammar`) checks its rule notation while building and expands
  into one nominal struct or enum per parser rule, plus `NameRule` and
  `NameToken` enums (`Name` names the start rule in PascalCase). Lowercase
  rules are parser rules, uppercase rules are tokens (with `fragment` helpers
  and `-> skip` rules), `'…'i` matches ASCII case-insensitively, `<assoc=right>`
  marks right-associative left-recursive operator alternatives, and `# Case`
  labels enum alternatives; fields bind with `name=…` and list fields with
  `name+=…`. Each generated rule type carries `parse(text)` returning the value
  or `GrammarError`, `parse_into(text, ^sink)` streaming events into a
  `GrammarSink`, and `print()` / `print_into(^out)` formatting values back
  through the grammar's checked printer plan. A grammar that declares
  interpolation holes via `HOLE<slot=SlotName>` also generates a `NameSlot`
  enum plus `parse_parts(parts)` and `check_parts(parts)`; `check_parts`
  returns the `DSL` handshake's own `DSLParseResult<[String], NameSlot>`
  (one error per resync point, each hole's slot, the parts as the shape) for
  `DSL` impls to read. A `DSL` impl that declares `grammar()` instead of
  `parse` is checked by that grammar: its first parser rule must take the
  whole body, a `{expr}` hole only where the grammar has a `HOLE`.
  Grammar analysis refuses notation errors, undefined rules, start-rule
  mismatches, non-operator left recursion, ambiguity within three tokens,
  empty repeats, token clashes, invalid field shapes, and unprintable token
  pairs while building (`Examples/Text/Grammar/{Ini,Calc,LogLine,Heads}.jet`).
  Core's `URL` (`Core/Net/Syntax/URL.jet`) and `Regex`
  (`Core/Regex/Syntax/Regex.jet`) surfaces parse and validate directly through
  their `Grammar{…}` definitions without hand-written parser fallbacks.
- A marker is a struct whose fields are its arguments, with one
  `impl Marker { … }` block in its body. `Marker` is a Core trait
  (core.prelude) whose constants are the settings: `sites: [Site]`,
  `repeatable: Bool{false}`, `owns_menu: Bool{false}`,
  `inherits: Bool{false}`, `resolution: MarkerResolution{.SiteBound}`,
  `scopes: [MarkerScope]{[]}` and `jumps: MarkerJumps{.Transparent}`. Every
  marker's legal attachment points (`sites`), lexical reach (`scopes`),
  inheritance (`inherits`), and combination rule (`resolution`: `.SiteBound`,
  `.Override`, `.Merge`, or `.Tighten`) are read uniformly from its
  declaration alone across every site, with no per-marker site exceptions; a
  `.Method` site maps into the `.Function` scope. `#Policy(...)` accepts
  `.Statement` as well as `.Package`, `.Module`, `.Function`, `.Method`, and
  `.Block`: a Statement-site `#Policy(...) stmt` application is a `.Block`
  scope covering that single statement alone (adding no extra `MarkerScope`
  variant) and joins the same outer-to-inner `.Tighten` ladder, so an inner
  block or statement may tighten an enclosing policy and never widen it
  (E0355; `Examples/Metaprogramming/Attributes/PolicyScopes.jet`). The
  `jumps` setting is the body's jump class under the composition laws' Law 8
  (`.Sealed`: no `return`, `break`, `skip` or failure may leave it, E0519;
  `.Unwinding`: jumps leave after the exited scopes' cleanup;
  `.Transparent`: jumps pass through). Every non-wrap Prelude marker with a
  `.Block` or `.Statement` site writes it, and the compiler build refuses one
  that does not, so a new body marker can't land unclassified. A marker with
  a `wrap` member never declares `jumps` (nor `inherits`, `resolution`, or
  `scopes`, E0978): its jump class is derived from the wrap role because its
  body lowers as the closure `call` passed to `wrap`, so failures (`!`/`?`)
  pass to `wrap` while `return`, `break`, and `skip` cannot leave a wrapped
  block (E0983). The block gives them as `name: value`
  (`sites: [...]`, `repeatable: true`, …), checked like any trait
  constants (E0933-E0937), and code reads them as `T.sites`
  (Examples/Metaprogramming/Attributes/MarkerSettings.jet). The `///` doc
  above a marker's struct is its purpose. For a marker of
  Prelude/Markers.jet the registration row carries it, so editor hover and
  `jet explain #Name` show it beside the marker's declaration, sites, scopes
  and jump class, and go-to-definition opens the struct in the toolchain's
  Markers.jet. Every marker the Prelude or Core declares has such a doc (the
  `marker_declarations` guard). `group` and
  `companion` are declaration syntax, not constants, and a group implements
  no `Marker`. The template
  is `expand: fn(self, target: Target) { … }`. A trailing list field
  takes its items as separate arguments at the use site. A
  `wrap: fn(self, call: fn() -> R) -> R` member makes a wrap marker: the
  compiler lowers it into each function, method, value, value block or
  marked block statement it marks as
  `M{…}.wrap(fn() { body })`, written markers outermost first, and
  `apply(M(…), f)` wraps a function value the same way (E0978-E0980, E0982,
  E0983; [Wrap markers](Reference/metaprogramming.md#wrap-markers),
  Examples/Basics/Functions/WrapMarkers.jet). Each application of a package
  marker charges its role, `Meta.Note`, `Meta.Check`, `Meta.Generate` or
  `Meta.Wrap`, to the package declaring it; the roles are deny-only, and a
  root `authority.deny` or the package's grant line `{ deny: [...] }`
  refuses the application (E1220).
  The block may also hold the marker's call rule,
  `check: fn(self, call: CompilerCall) { … }`. While the
  compiler checks a program it runs the rule at each call of a function or
  method that carries the marker, and at each method call on a type that
  carries it, a call of a member the type lacks included. A
  `web.form(Model, action: submit)` call is heard by the rules of the
  model's markers as `form` called on the model with the action alone; Core's
  `#Web.Form` rule rejects an action that does not take exactly the model
  (E2474). `call` is a
  CompilerCall: its written `name` (a CompilerName), its `args` in written
  order and its `receiver`, each a CompilerArg with its `label`, `type` (a
  Type; `_` when the argument's own check fails), `value`, the
  `function` it names, its `span`, the parts it is `written` with and its
  `expr`. `expr` is the argument's written expression as an ExprInfo tree:
  each node has a `kind` (`.Lambda`, `.Block`, `.Let`, `.Param`, `.Name`,
  `.Field`, `.Binary`, `.Unary`, `.Call`, `.Method`, `.Try`, a literal
  kind, `.Template`, `.List` or `.Other`), its `text` (the name, member,
  operator, literal or bound name), its `type` (`_` when the build does
  not know it), its `span` and its operands in `args`.
  `fn(u) { u.age >= 18 }` is a `.Lambda` over the `.Param` `u` and the
  `.Binary` `>=` of the `.Field` `age` and the `.Int` `18`, typed as the
  lambda's result; a lambda body of more than one expression is a `.Block`
  of its statements, each binding a `.Let` over its value. A String with
  holes is a `.Template` of its text runs (each a `.String`) and its holes'
  expressions, and `call()!` a `.Try` of `call()`. Each call
  in a FunctionInfo's `recorded` carries `loops`, the loops around it in
  its function's body, outermost first, each as the Type of the collection
  it walks (`_` for a range, counted or condition loop). An
  argument that names a declared
  function by its bare name, as `f.reflect()` resolves it, carries that
  function's FunctionInfo in `function`; any other argument's is None. A type
  name (`Checkout`) checks where a `Type` is expected and is heard as that
  `Type` value. `value` is the Dyn the
  argument's `encode()` returns when the build knows the argument (a
  literal, a module constant, also one that names another constant, or a
  struct, enum case or list literal of known parts): a Bool, an Int or
  fixed-width integer, a Float or F32, a Char or a String, a list of these,
  and a struct or enum whose Encode is the derived one with no codec option,
  its fields plain values and its cases without payload or with one value.
  A `Path{…}` literal has no Encode and is heard as the Text of its path, and
  a `Type` as the Text of the path it names (`"main.Checkout"`).
  Any other argument's `value` is None
  (an optional field, a byte list, a generic type, a written codec, a
  value only the run knows). An argument written as a String literal with
  at least one hole carries its parts in `written`, a
  `[CompilerWrittenPart]` in order: a `.Text{text}` for each run of text
  and a `.Hole{name, span}` for each hole, its `name` the hole's bare name
  or None for any other hole (`"/users/{id}"` is a Text and a Hole named
  `id`). Any other argument's `written` is None: a literal without holes,
  a constant, a local, a literal in parentheses. The call's `span` runs
  from its name to its last argument.
  `reject(finding, at: part)` ends the rule
  with a value whose type implements `Diagnostic`, raised at `part`'s span:
  the call, `call.name` or one argument, the call when `at:` is not written.
  An `.Error` finding rejects the call, and the rejection replaces the
  call's own errors; a `.Tidy` finding is a lint and a `.Report` finding
  reports nothing, and neither rejects the call. A call the rule lets
  through keeps its own checks. The calls one rule hears in a pass run as
  one batch, so a rule costs one evaluation per pass plus its body per
  call. Rules run with one meaning under `jet check`, `jet run` and
  `jet build` at every tier. A `check`
  whose signature differs is E0907, a second one E0105.
  A rule that pairs calls also declares
  `row: fn(self, call: CompilerCall) -> String? { … }` and takes the
  earlier call as `check: fn(self, call: CompilerCall, first:
  CompilerCall?)`. `row` names what a call adds to its table, or None for a
  call that adds nothing the build knows. A call's table is its receiver:
  one binding, a binding assigned from another, or one chain of calls; a
  function's calls have one table per body. `first` is the earliest call of
  the same table and row that always ran before this one, written earlier
  in the call's own block or a block around it, and None when no such call
  exists. A call one registering call makes in place of another (a marked
  method of a mounted value, or a convention file's page under
  `.routes(from:)`) is heard too, and its CompilerCall's `source` names the
  file it stands for; a written call's is None.
  `reject(finding, at: part, also: other, label: "…")` raises the finding
  at `part` with a second span `other` labeled `label`. A `row` without a
  three-parameter `check`, or a three-parameter `check` without `row`, is
  E0907; a second `row` is E0105. Core's HTTP and App route tables are one
  such rule: two routes of one table with one method and path shape are
  E2804, reported at the later one beside the earlier.
  A marker may also declare
  `lower: fn(self, call: CompilerCall) -> CompilerLowering? { … }`. At each
  direct call of a function the marker marks that its `check` lets
  through, `lower` answers None to keep the call as written, or a
  CompilerLowering: the `function` its own module declares and the `args`
  of the call that replaces it, each a `.Text`, `.Int` or `.Bool` literal
  or `.Written{expr}`, the part of the heard call an ExprInfo the rule read
  from `CompilerArg.expr` stands for. The replacement is checked in the
  call's place, as if written there, and runs at every tier. A
  `lower` whose signature differs is E0907, a second one E0105; a
  `function` the module does not declare, or a `.Written` expression that
  is no part of the call, is E0916.
  A function marked `#On(compiler.settled)` takes the `compiler.Round` and
  returns `[CompilerRejection]` (E0930 otherwise). Once the program checks
  with no errors, each such function of a loaded module (the package being
  compiled, a dependency package or a loaded Core module) runs as
  compile-time code on the settled round, whose `functions` hold the
  FunctionInfo of every function and written method the program declares
  (its name, module, span, markers, `type_params` by name, effect rows,
  direct `callees`, each by its `identity`, a method's `main.Point.norm`,
  and `recorded` calls); each
  MarkerInfo names its `identity`, the module declaring the marker struct
  and the struct's name (`app.Job` for a written `#App.Job`), and
  each `reject(finding, at: part)` it returns is reported like a rule's,
  at `part`. In the hook, `at:` is required and `reject` makes the
  CompilerRejection value instead of ending the function. A hook reads the
  program; it does not change it.
  `expand` runs at each site its `sites` names, and `target` is the record a
  derive reads there: a struct's or enum's TypeInfo, a field's FieldInfo, an
  enum case's CaseInfo, a method's MethodInfo, a function's FunctionInfo, an impl's
  TypeInfo, a code module's ModuleInfo (`name`, `identity`, `types`,
  `functions`, its written `markers` and its `comments`), the package's
  PackageInfo for a
  `.Package` marker, and a `.Block`'s text
  (Examples/Metaprogramming/Reflection/MarkerSites.jet). An `expand` body's
  `reject(finding)` raises the finding at the marker, and
  `reject(finding, at: part)` at the span of `part`, a reflected record of
  the target such as one of its fields' FieldInfo. A marker on the
  package record is a header line above `package.jet`'s first field
  (`#Stamp("package")`); it resolves in the entry
  module, is placed in `package.jet`, and what it generates joins the entry
  module (Examples/Metaprogramming/Reflection/PackageMarker). fn build's
  `b.program.packages()` holds one PackageInfo per package: its `name`,
  `identity` and `version`, the ModuleInfo of each of its file `modules`,
  all their `types` and `functions`, and its `settings`. Each SettingInfo
  names a declared setting, its `type` (a Type: the type's module-qualified
  `identity` and its printed `name`), its `default`, the value this build
  `selected`, and its `contributions`: one ContributionInfo per writer, least
  explicit first, with its `value`, its `source` (the SourceSpan of the
  manifest entry that writes it; a `build: fn` or `--set` writer's names no
  file and is empty), its
  `kind` (ContributionKind: `Declaration`, `Profile`, `Build` or
  `CommandLine`) and whether it is the `selected` writer. Every value is a
  PreparedValue of the setting's type: `.Int`, `.Float`, `.Bool`, `.Char`,
  `.String`, `.Enum` (a PreparedCase), `.List`, `.Struct` (a PreparedStruct)
  or `.Unit`, the cases of the compile-time value algebra. The build takes
  its settings from the built package alone, so any other package lists none
  (Examples/Metaprogramming/Reflection/PackageSettings).
  Comments, documentation and marker arguments stay distinct. A TypeInfo,
  FieldInfo, MethodInfo or FunctionInfo lists its declaration's
  `documentation`: the `///` lines written directly above it, read up past
  its markers, its `priv` and any other comment, until a blank line
  or other code. A ModuleInfo lists every comment written in its file as
  `comments`. Each is a CommentInfo: its `text` without the `//`, `///` or
  `/* */` and one space after the opening, its `span` (a SourceSpan: the
  module's source `file` and the byte offsets `start` and `end` into its
  text), and its `kind` (CommentKind: `Line`, `Block` or `Documentation`).
  The lexer finds comments, so a `//` inside a string or a marker argument
  is text
  (Examples/Metaprogramming/Reflection/CommentsAndDocs).
  `b.program.definitions()` lists every declaration with its DeclarationKind,
  its dotted `path` and the `scope` that holds it. The `path` of a type,
  function, method, trait or constant is its record's `identity`, and
  `traits()` and `constants()` list the TraitInfo and ConstantInfo a module
  declares, each with its `identity` and `scope`. A SettingInfo carries its
  `identity` and, as its `scope`, its package's identity; `complete()` says
  whether every body checked
  (Examples/Metaprogramming/Reflection/DeclarationFacts).
  The template's row is `Meta.Generate`, which `expand` may write as
  `-[Meta.Generate]>`; a read-only lint writes `-[]>` and may reject or warn
  but writes no declaration (E0775). Reading the program needs no effect,
  and any other row entry is E0774.
  The template holds the members it generates: on a type or impl site a
  `name: fn(…)` written directly in `expand` is a member of the marked
  type, with no nested `impl`, and on a function or block site it is a
  module item. A body-level `#if` expands only its chosen branch,
  and `#loop` writes its items once per value.
  A package marker reads its target, adds checked items and rejects code;
  only Jet's Prelude markers set the checking settings `scopes`,
  `inherits`, `resolution`, `owns_menu`, `companion` and `jumps`, which in a
  package marker are E0936.
  A fixed named group instead is a field-less marker struct whose block sets
  `group: #[Inline, Scalar]`; it has at least two members and no parameters,
  and expands through the same
  argument, site and duplicate checks as its written members. Gates, refusals,
  unregistered markers and other named groups cannot be hidden inside it
 .
  Markers declared by the current module, or by another file of its package's
  namespace, may be bare; imported markers always
  name their local import alias in PascalCase, acronyms in caps, as in
  `#Web.Get(...)` through `use web: core.http.server`;
  a lowercase library part is E0087. A qualified marker that no imported
  module declares is E1023, one declared inside a `priv module` is E0605, and
  one whose import path reaches two declarations is E0086. Group members bind
  in the declaring module, not in whichever module applies the group. A public
  group cannot publish a private member.
- Decimal `Int` and `Float` literals are exact arbitrary-precision values.
  A decimal `Float` has digits on both sides of `.`, with an optional `e` or
  `E` exponent. `_` may separate digits. `0x`, `0o`, and `0b` introduce
  integer literals. A base prefix without digits is E0001. Unary `-` is an
  operator, not part of a literal. A whole-number literal in an operator
  expression adopts a fixed-width peer when that peer can represent it;
  otherwise it remains `Int`. Ordinary numeric widening then applies. A typed
  or destination-owned literal is checked against that destination's range
 .
- Bare decimal literals (`2.5`, `0.0`) default to 64-bit IEEE 754 `Float`
  (`F64`). In contextual `Decimal` positions (`Decimal{19.99}`, `Decimal`-typed
  parameters, fields, bindings, and operations with a `Decimal` operand), bare
  decimal literals parse directly as exact `Decimal` with zero binary-float
  rounding loss, while `Float` and `Decimal` variables remain strictly
  separated. Number literals take no `i`, `j` or `k` suffix: `Complex` and
  `Quaternion` are DSL types whose bodies write those units, so
  `Complex{3 + 4i}` is a `core.math` `Complex` and
  `Quaternion{1 + 2i + 3j + 4k}` a `Quaternion`
  whose `*` operator computes the Hamilton product and whose
  `Quaternion.from_axis_angle` and `.rotate(Vec3)` perform 3D rotations.
- `F16` (IEEE 754 binary16) and `BF16` (bfloat16: binary32's sign and 8-bit
  exponent with a 7-bit fraction) are low-precision float numbers: `F16{1.5}`
  and `BF16{1.5}` construct and display `1.5`, conversion to and from `Float`
  and `F32` rounds to nearest-even and reads back exactly, and each `+`, `-`,
  `*`, `/` and unary `-` computes in `Float` and rounds the exact result once,
  so it is the correctly rounded operation on every level. `F8E4M3` and
  `F8E5M2` are the OCP 8-bit storage formats: `from_float`/`from_f32` and
  `Float{x}`/`to_f32` convert, `from_bits`/`to_bits` give the byte, and they
  carry no arithmetic. `F8E5M2` keeps IEEE infinities and NaNs (largest
  finite value 57344); `F8E4M3` has no infinity and one NaN pattern per sign,
  so its largest finite value is 448 and an infinity or a value that rounds
  past 448 converts to NaN. Fixed-endian numeric types (`U16be`/`U16le`,
  `U32be`/`U32le`, `U64be`/`U64le`, `I16be`/`I16le`, `I32be`/`I32le`,
  `I64be`/`I64le`, `F32be`/`F32le`, `F64be`/`F64le`) store their value in the
  declared wire byte order with natural scalar size and alignment in structs
  while computing as ordinary numbers.
- A local name for a number reads as its number would. A
  `:` binding of a number literal with no width or type suffix, a negated
  one, or arithmetic on such literals and names keeps that literal; a use
  that refuses the name's own type reads it as the literal written there:
  `y: 2.5` passed to a `Float` parameter is the `Float` 2.5. A use its own
  type serves reads the name unchanged, and a number that does not fit the
  use is the error that number written there gets (`big: 300` read as a `U8`
  is E1003), pointing at the number. A changeable binding takes the type of the
  first use that refuses its default, where the literal fits; a second use
  that needs another type is one E0112 naming both uses, and a later write of
  a value that type refuses is E0108 pointing at the use that decided it.
  A module constant bound to a number literal with no written type
  (`LIMIT: 200`) reads the same way at a use in its own module; a constant
  with a written type, or computed from other constants, keeps its type.
- Explicit conversion is destination-owned:
  `Target.from_source(value)`. Numeric narrowing is fallible; safe widening is
  implicit where the numeric decisions allow it. Numeric-backed distinct and
  unit types use the same source-kind names. Text interpretation is
  `Target.parse(text)`. Source-owned `to_*` conversions, casts, and a neutral
  `convert` helper are not Jet syntax.
- Safe integer widening is one rule at every place a value meets a declared
  type: call and Core-call arguments, returns, local and place assignments,
  struct-literal fields, and list and map items. A whole number passes where
  the declared whole-number type (or the payload of a declared optional) holds
  all of its values: `Int(1..100)` and `U8` into `Int`, `I8` into `I16`,
  `Int(1..10)` into `Int(1..100)`. `U64` does not pass into `Int`, and
  narrowing is never implicit; that crossing is `Target.from_int(value)`.
- A `Duration` is a signed whole-nanosecond `i64` carrier. Construct one with
  `Duration.nanoseconds`, `.microseconds`, `.milliseconds`, `.seconds`,
  `.minutes`, or `.hours`; non-finite and out-of-range input produces
  `RangeError`. `duration.in(.Unit)` reads one whole unit, truncates toward
  zero, and cannot fail, so it is a plain `Int`; `total_in(unit)` preserves the
  fractional value. `round` supports the
  nine canonical rounding modes. `abs`, `negated`, `sign`, `is_zero`, and
  `difference` operate on the exact carrier. The `ns`, `us`, `ms`, `s`, `min`,
  `h`, and `d` suffixes resolve through the canonical Time family
 .
- Civil time keeps calendar and elapsed time separate. `LocalDate` provides ISO
  week fields, construction, calendar replacement, period arithmetic, checked
  formatting, and `until`/`since` with explicit rounding. `LocalTime` keeps
  nanoseconds and supports `Duration` arithmetic, rounding, differences, and
  checked formatting. `DateTime` provides Unix second/microsecond/nanosecond
  views, sub-second fields, `Duration` and `Period` arithmetic, rounding,
  replacement, checked formatting, and `until`/`since`; `in_zone` changes its
  view without changing the instant, and `in_host_zone` views it in
  `time.host_zone()`: the zone `TZ` names, else /etc/localtime, else UTC; on
  the web target the host's `Intl` zone stands in for an unset `TZ`.
  The format patterns' no-pad flag `%-H %-I %-M %-S
  %-d %-m %-j` drops the leading zero. `ZonedDateTime` adds explicit DST
  disambiguation, RFC 9557 round trips, transition queries, `start_of_day`,
  `hours_in_day`, `with_time`, and `with_zone`. `Period` exposes its parts,
  sign, absolute/negated/add/sub operations, and anchor-dependent totals.
  `Instant.elapsed()` returns a `Duration`. `largest_unit` is accepted by the
  Temporal-shaped difference calls, but Jet's canonical return remains an
  exact `Duration`; calendar totals need an explicit date anchor. Jet has no
  separate `YearMonth` or `MonthDay` types without a later owner-ratified type
  decision.
- `true` and `false` are `Bool` literals. A line break ends a statement: the
  lexer inserts an internal terminator after a line ending a statement; a
  leading `.`, binary operator, or logical operator continues the expression.
  A `;` is that line break written on one line: it
  stands only where a line break would end the statement (E0447 elsewhere),
  not right after an arrow body (E0450) with code after it (E0448),
  and not inside a member list, an argument list, a type, a loop header or an
  interpolation hole (E0373); `jet fmt` writes the line break. The lexer
  recovers from bad characters and reports every lexical error found in one
  run.

## Core grammar

The following compact grammar shows the surface that the rules below rely on;
the parser and the [syntax registry](../../Compiler/JetFoundation/Data/Syntax/) own the
complete token ledger. The grammar's own `;` ends a rule; a source `;` is the
internal terminator `NL`.

```text
program  = { item | module-binding | script-stmt } ;
script-stmt = stmt ;
item     = func | struct | enum | trait | impl | alias | distinct | use | test
         | comptime ;
func     = "fn" ident [ type-params ] "(" [ params ] ")"
           [ result ] body ;
result   = ( "->" type [ "from" ident { "|" ident } ]
           | effect-row [ "->" type [ "from" ident { "|" ident } ] ]
           | "!" error-type )
           [ effect-row ] ;
effect-row = "-[" [ effect { "," effect } | ".." ident ] "]>" ;
body     = "{" { stmt } [ expr ] "}" | "->" expr ;
params   = param-or-zone { "," param-or-zone } ;
param-or-zone = param | "/" | "*" ;
param    = [ "#Root" ] ( [ "&" | "^" ] "self"
           | ident [ ident ] ":" [ "&" | "^" ]
             [ "..." ] type [ "from" ident { "|" ident } ]
             [ "{" expr "}" ] ) ;
module-binding = [ "#Track" ] [ "^" ] ident ":" expr NL ;
comptime = "@" ident "::" expr NL ;
alias    = ident [ type-params ] "::" type NL ;
stmt     = binding | assign | if | loop | "break" | "skip"
         | "return" [ expr ] | result-handler | expr ;
binding  = [ "^" ] ident ":" expr NL | pattern ":" expr NL ;
pattern  = ident | ".{" ident { "," ident } [ "," ".." ] "}"
         | "[" [ ident { "," ident } ] "]" ;
fence    = "<:" ( ident | expr ) { "," ( ident | expr ) } ":>" ;
assign   = place ( "=" | "+=" | "-=" | "*=" | "/=" | "/%=" | "%=" | "%%="
                 | "<<=" | ">>=" ) expr NL ;
```

A parameter's access marker is on its type (`x: ^T` or `x: ^^T`); receivers
write `^self` or `^^self`. A type is never written between a binding name and its
binding sigil. Types ride values (`Type{…}` or an expected-type-inferred
`{…}`), or appear on signatures and fields. A binding has no type annotation:
`name: Type: value` and `name: Type := value` are not Jet.
View-typed parameters may add `from owner` or `from owner | other_owner`; the
names identify sibling owners in the published provenance relation.

An `alias` and a constant share the `name: …` spelling; meaning, never
casing, separates them. A declaration with type parameters, or whose right side
parses only as a type, is an alias. A bare path right side (`RNG:
random.RNG`, `MAX: other.MAX`) is resolved: it is an alias when the path
names a type and a constant otherwise, and ordinary scoping decides a name that
is both. `alias` is not a keyword. An alias's
constructor takes its target's body: `Grid<Int>{[1, 2], [3]}` lists rows as
`[[Int]]{…}` does, and `Table<Int>{"a": 1}` lists entries as `[String: Int]{…}`
does.

`if` and `loop` also have expression forms. The essential productions are:

```text
if       = "if" cond effect-body
           { "else" "if" cond effect-body } [ "else" effect-body ]
         | "if" [ subject comparison ] "{" arm { arm }
           [ "else" "->" arm-body ] "}" ;
arm      = arm-head "->" arm-body NL ;
loop     = [ ident "::" ] "loop" loop-head loop-body ;
loop-head= [ cond ]
         | source-clauses [ "if" cond ]
         | "^" ident ":" expr "," cond [ "," expr ] ;
source-clauses = source-clause { "," source-clause } ;
source-clause = ( ident | "(" ident "," ident ")" ) "in" expr
                [ "," expr ] ;
loop-body= effect-body | "->" value-arm-body ;
effect-body = block | "->" non-if-stmt ;
```

The expression parser uses precedence climbing. From weakest to strongest,
the relevant operators are `||`, `&&`, comparisons, `|`, `~`, `&` and `&~`,
shifts, `+` and `-`, `*`, `/`, `/%`, `%`, `%%`, unary `-`, Boolean `!` and
the complement `~`, then calls, field/index access, identifiers, literals, and
parenthesized expressions. Integer bits are the infix `&`, `|`, `~`
(exclusive-or) and `&~` (and-not), the prefix complement `~`, and the updates
`&=`, `|=`, `~=` and `&~=`. `^` is not an operator; power
uses `pow`.

## Values, expressions, and calls

Jet's primitive value types include `Int`, `Float`, `Bool`, and `String`, as well
as the fixed-width numeric, character, collection, option, result, tuple, and
user-defined types described below. Local inference keeps the type on a value
head when needed; a headed literal whose fields or elements do not match its
head is an ordinary type error.

An expected tuple type flows to its fields by position or by field name.
For example, a declared `{lines: [String], at: Int, message: String}` return
type gives an empty `lines: []` field the element type `String`; it does not
default that field to `[Int]`. The same contextual rule applies at call arguments.

An executable entry is `run: fn`. An executable `run` has no parameters, or has
one parameter whose type is a CLI-derived program struct; it returns `()` or a
unit-fallible result. The checker gives an omitted entry
contract the default fallible `Result<(), Err>` carrier, so source may use a
plain `run: fn() { … }`. An explicit unit-fallible contract names its error,
for example `run: fn() IOError!`; a bare `!` is not a contract. Other output
kinds have their own entry contract. Notebook and REPL evaluation may construct
an explicit entry for the submitted fragment.

At ordinary file scope, `name: value` declares an immutable module global and
`^name: value` declares a mutable module global. Either initializer is any
expression, computed while building and stored in the program. Every read of an immutable global is an
ordinary copy. A mutable global starts from its computed value, which may be
any storable value, `[U8]`, `[T]`, maps (tuple, enum and struct keys
included, a key type's `KeyBy` order applied while building),
structs holding them and exact Ints beyond a machine word included: the
program starts holding it as data laid out while building, with no copy at
startup, and an assignment replaces it. Only a starting
value that holds a runtime handle such as a `Shared` cell, which can't exist
while building, is built once, on the global's first use, from the value
computed while building. A
`#Persist ^name` global's initializer is a tier-stable scalar literal; any
other initializer is E0622. No code runs before `run: fn`: an
initializer that stops, reaches the outside world, reads the task context
(`context.<field>`, itself or through any function it calls), or can't run
while building is a build error (E0643), the same on every tier, and so are
initializers that read each other in a cycle, one that reads itself included
(E0338). A context read would see the build's root context, not the reader's,
so no such value is ever stored. A `name: Shared{value}`
global holds one process-wide cell: the build computes `value`, literal data
or a checked pure construction such as a call of a pure function (no call
that stops, waits, fails, reaches the outside world, captures a task or
world, or reads another holder, which is E0643), and every read
shares the one cell. The first read on any tier builds the cell and
publishes it once, even when tasks race to make that read: no reader ever
sees a half-built cell, and every other racer gets the published one. The
handle is a constant, always present: assigning, moving or lending it `^` is
refused like any `:` binding, and its contents change only through the
cell's ordinary statement lock, `#Transact` or expert guards. A
`#Persist NAME: Shared{value}` holder is such a holder that `jet dev` reload
keeps by its module and name; `#Persist ^name: Shared{value}`, whose handle
an assignment could replace, is E0647. A mutable
`^name: Shared{value}` global holds such a cell until an assignment replaces
it. A declared point, a global whose whole value is `event.point<T>()`,
`event.hook_point<T, R>(fallback)` or `event.decision_point<T, E>(policy)`,
is one process-wide event, hook or decision hook, and the global is its
identity: a carrier is a runtime handle the build can't make, so the build
keeps only the fallback or policy, which must be literal data, and the
program makes the carrier at its first read, once, and every read, from any
task, shares it and its listeners; a mutable `^name: event.point<T>()`
global starts from a fresh carrier made at its first use. A point's name may
be snake_case or ALL_CAPS, and its constructor is refused anywhere else
(E0644). `NAME: event.new<T>()` still declares an event point while Core's
own `app.LIFECYCLE` is written that way. Any other global holding an event is
E0643. A global `Name: Grammar{…}` declares a grammar when its head
resolves through the file's `use` table to `core.grammar.Grammar`, through an
imported item or a module alias, never by its spelling: its name is the
PascalCase name of the start rule, not an ALL_CAPS constant (E0357), and a
head that resolves anywhere else, a type the file names `Grammar` included,
declares nothing. Only an explicit
`#run { … }` reads build
inputs. Both globals are visible to functions in the file; only the mutable
form may be assigned after initialization. A local value whose call reads a
mutable global, itself or through any function it calls, is computed when
the program runs it, never while building, on every tier: the program may
have assigned the global by then.
Ordinary single-task code reads and writes a mutable module global directly:
any function may assign it, edit it in place (`enemies.push(e)`,
`frame[at] = value`, `player.lives -= 1`) or lend it `^` to a call, the same
on every tier (see `Examples/Basics/ModuleVariables.jet` and
[Module variables](Reference/module-variables.md)). A loop over a
mutable module global borrows it for its whole body, so a call in that body
that may write the global, itself or through any function it calls, is
refused (E0212); loop over a copy, or make the changes after the loop. A
call that lends a mutable module global `^` holds it until it returns, so a
callee that also writes it by name, itself or through any function it calls,
is refused the same way (E0212).
Inside a lexical `#Task(.Group)`, children borrow sendable globals for reading
with zero copies and may disjointly write separate globals (conflicts report
E1101; detaching a child that borrows a global reports E1106); `#Task`,
`#Task(.Race)`, `#Task(.Any)`, and `para_*` workers borrow sendable globals for
reading and refuse writes (E1101). Outliving tasks outside a lexical
`#Task(.Group)` (or spawned through a `Group` parameter) cannot touch a mutable
module global, `#Persist` included (E1102, naming the global and the call that
reaches it). `#Export(c)` functions and C callbacks, which C may call on any
thread, cannot touch an ordinary mutable global (E3219), and pure (`-[]>`)
functions cannot read or write changeable module state (it reaches
`State.Read` or `State.Replace`, E0740), nor can `#Memo` functions (E0938).
Each function's touch set, the mutable module globals it reads or writes,
itself or through any function it calls or takes as a value, is a checked
fact no signature writes, the reach these rules refuse; `jet inspect rights`
shows it and `jet doc` lists it with a function's signature. An inline or generic
module body declares `^name: value` the same way, one global per instance.
Use `Shared{…}` for shared concurrent mutation, or a raw word whose every
write sits inside `#Unsafe` for low-level synchronization. Under `jet test`, every mutable module
global, `Shared{…}` holder, event point, and `#Memo` cache resets between tests
after any leftover tasks settle (see `Examples/Concurrency/GlobalStateSafety.jet`).
Typed scalar literals such as `I64{0}`, `I64{-1}`, and `F32{1.25}` retain their
checked scalar type in module storage; in a `#Persist` global the
inner value must still be literal data, not a call or arithmetic expression.
Inside a function, the same spellings are local bindings. A `#run { … }` inside a function runs
while building, before any call, so it reads the function's prepared `#run` locals but not its
run-time locals or parameters (E0640).
In an entry file whose top level holds
statements and no `run: fn`, every top-level line is the program's entry, in order: its statements
run, and its bindings other than ALL_CAPS constants are locals of that entry. A function declared
in the file may use them: the checker gives it one label-only parameter per local it names, `^`
when its body changes the local, whose default is the local itself, so each call in the file
passes the caller's binding and a call from elsewhere, such as a `#Test`, passes it by name
(`note("x", count: c)`). The function's own parameter or top-level local of the same spelling
hides the file's local. A method gets no such parameter and keeps E0107. A function also takes the
locals the functions it calls reach. A call made before a local it needs is set is E0107, naming
the function, the chain of calls and the line that sets the local. A function that changes a local
is E0227 when used as a function value and E1101 when called in a task, and an argument that
overlaps one of its extra parameters is E0204; each text names the extra parameter. Hover and
`jet inspect expand --lens callable-signature` show the extra parameters. A program is either
script style or one `run: fn` entry, never mixed: top-level statements anywhere in the program's
load graph, package or project beside a `run: fn` there (in any module, nested module or
generated file, or bound by an import such as `use { run: other.main }`), or in a file other than
the entry, are E0621, which names both sites. A Core module's `run` is not an entry.
A compile-time constant is an ordinary ALL_CAPS name, `NAME: value`,
described below. A value computed while building is `NAME: #run value`, a
build-time branch is `#if condition { … }`, and a build-time block is
`#run { … }`. Constant and local-name
repairs use the same canonical identifier-casing algorithm as semantic
diagnostics.

Names cannot shadow an existing name in the same scope (E0118), and definitions
are unique (E0105). A name that would shadow a built-in is rejected with E0106,
including a type named after a built-in type such as `Unit`, `Queue`, or `Set`;
unknown names and types are E0102/E0107 and E0119, with suggestions where the
checker has a useful candidate. A dotted type path is E0119 unless it names a
declaration through a module the file has in scope: `core.World` names
nothing, and a file names a Core type through the module it imports
(`use core.math`, then `math.Point2`; `core.math.Point2` is E0119 with that fix).
`use core` binds the Core root itself, so a file can write a qualified path
such as `core.text.trim(name)` or `core.files.read(path)` without a short
alias; a parameter or local named `text` or `files` then shadows nothing, while
a parameter that reuses an imported alias's name is still the tidy error L0538.
Text and byte pattern holes follow the same rule in every expression position:
`symbol == "{root}jet"` is refused if `root` already names a local, parameter,
or module constant. Use `symbol == ("{root}jet")` for interpolated equality,
or a new hole name to capture text. A reused Optional
name is not a flow refinement.

A statement fence expands one complete binding or expression statement per
entry. Multiple fences advance in lock-step. An ascending numbered range such
as `<: task1..task8 :>` creates or reuses the corresponding names. An expression
fence can also expand an ascending integer-literal range, so `<: 0..3 :>` has
four entries, while `<: (0..3) :>` keeps one range. Descending or non-literal
ranges remain one `Range` value. Expression fences accept expressions, as in
`print(<: "a", total(1, 2) :>)`; binding fences accept plain names. A fence is
not a list or destructure.

`#Track name: value` and `#Track ^name: value` attach the origin fact. Read
that fact as `value.reflect().origin -> OriginInfo?`; there is no runtime origin
projection.

Arithmetic `+`, `-`, `*`, and the numeric division operations use the registered
numeric widening law. `%`, `%%`, `<<`, `>>` and the bit sigils are integer-only.
`+` on `String` is a teaching error that points to interpolation. Compound
assignment follows the corresponding binary operator. Comparisons use the same
numeric widening law and return `Bool`; nonnumeric operands must have matching
types. `&&`, `||`, and `!` operate on `Bool` (E0110). `&&` and `||` are boolean
operators; a value alternative in an arm head uses `|`.

A changeable Float binding seeded with infinity (`Float.INFINITY`,
`Float.NEG_INFINITY`, `math.INFINITY` or its negation) whose every assignment
sets it to an `Int` uses the Float only as a sentinel. Each Int widens as it
is assigned, so the result reads `5.0` where the input held `5`. `jet check`
reports it as the tidy error **L0306** at the binding, naming the Int form: an
`Int?` that starts as `None`, or an Int that starts at `Int.MAX` or `Int.MIN`.
One assignment of a Float value, a compound assignment, or a borrow of the
binding keeps it quiet.

A control construct is an expression when it produces a value. Its result has a
type, but `If` and `Loop` are not types: deferred control uses lambdas, and
inventing construct types would duplicate that mechanism. The syntax and
semantics of a value-producing `if` or `loop` are therefore the same at every
execution tier.

`print` is an ambient prelude operation. It accepts one or more printable
arguments and writes one line per argument with a trailing newline. `eprint` is
the ambient stderr twin. Stdout is buffered the same way on every tier, for
`print` and for every `core.term.stdout()` write alike: a terminal stdout is
written at each line end, a pipe or file when its buffer fills, and an
explicit `flush()` writes what is pending at once.
Stderr is never held. Pending stdout is written before any stderr write, before
every read of stdin (so all that was printed is out before the program waits
for input), before a child process starts, and when the process stops. Stdin
is read through one shared buffer (a read of up to 64 KiB), so lines,
delimiters, byte counts, keys and whole-input reads may be mixed and see each
byte once.
`print` returns no error. When stdout cannot take the bytes that `print`
writes, the program ends at once. If the reader closed its end of the pipe,
the program ends quietly with status 141 (128 + SIGPIPE), which is the status
a shell shows for a writer whose reader left. Jet ignores the SIGPIPE signal
itself, so this status comes from the write error. For any other write error,
for example a full disk, a closed descriptor, or an I/O error, the program
writes one line `error: stdout: <description>` to stderr and ends with
status 1. A program that ends normally (its main returns, or it calls
`core.process.exit(0)`) writes its pending stdout first, and the same rules
apply to that write, so a program never ends with status 0 after it lost
output. A stop and an exit with a nonzero status keep their own status and
report. An interrupted write is tried again, and a short write continues
with the rest of the bytes. A `core.term.stdout()` write and its `flush()`
still return their `IOError` to the caller.
The explicit `core.term.print` and `core.term.eprint` operations each take one
`String`; use them for a qualified call rather than relying on ambient aliases.
`Float` prints a decimal part, so a negative whole-valued float is `-5.0`, not
`-5`. `input` is every line of the program's input, a lazy `Iter<String>`:
the lines of the files its arguments name, in order, else of standard input
(`loop line in input { … }`). `core.term.readline(prompt)` reads one line,
removes its trailing newline, and returns `String IOError!`; use `!!` to
recover from the error. `panic` is the
bug-stop builtin; `assert` and `assert_eq` are registered assertion builtins.
Other readable aliases are `Clock`, `Instant`, `Date`, `Duration`, `Path`,
`read_file`, `write_file`, `file_exists`, and `channel`. The comptime-gated
names are `embed_file`, `embed_bytes`, `find`, and `fetch`; `random` remains
qualified as `core.math.random`.
A user declaration shadows a readable prelude alias; the language-owned built-in
names remain reserved. In member access, the nearest local value binding also
shadows an imported module alias or an implicit Core module name: `term.len()`,
`hex.bytes()`, and `time.contains(name)` use the local receiver when one exists.
An unshadowed module alias can qualify a declared enum and its variants while
retaining that enum's source-owned identity. `#NoPrelude` disables the readable
prelude aliases for that file, so use the qualified Core call instead.

`min(a, b, ...rest)`, `max(a, b, ...rest)`, and `clamp(x, lo, hi)` are prelude
functions over one ordered type `T: Comparable`: Int and the sized integers,
Float and F32, Decimal, Duration, Instant, String, Char, or a type that
implements Comparable. `min` and `max` take two or more arguments and return
the first least or greatest one. All three order by `compare`, so a Float
follows IEEE 754 totalOrder (-NaN < -inf < ... < -0.0 < +0.0 < ... < +inf <
NaN): `max(Float.NAN, 1.0)` is NaN and `min(Float.NAN, 1.0)` is `1.0`;
`core.math.min_float` and `max_float` are the Float pair that skips a NaN
operand. `clamp` accepts reversed bounds, so
`clamp(x, 10, 0)` clamps to `0..=10`. They are ordinary Core generics
(`core.prelude`), so they evaluate at compile time (`LIMIT: max(4, CORES)`).

Automatic Core source loading and readable-prelude alias injection use identifiers
from the canonical lexer, including code inside string interpolation.
Text inside string literals, raw/foreign payloads, and comments is data, not
identifier demand; explicit imports and their dependency/private-part closure
are unchanged.

The readable prelude is a closed set. A candidate must satisfy its seven
membership tests: measured frequency; total and safe behavior; names that never
carry semantics; no better home; first-hour coverage; one fixed set for every
file; and collision-conscious naming. A top-level user function that replaces
an alias still wins in its file, and is the tidy error L0510 (rename it and its
calls); adding a name uses the edition migration lint L2001. Prelude entries
may be total or return a `Result`, but may not add an implicit conversion.

Functions support multiple arguments, checked arity (E0104), and checked
argument types (E0112). A function with a non-unit success result must return
that result on every path (E0114). A parameter may have a default, written on
its type as `f: fn(x: Int{0})`. The braces hold one value of that type; an
empty `T{}`, as in `xs: [Int]{}`, is the empty value `T{}` names in an
expression, for parameter, field and trait constant defaults alike. A call-site
label binds by the public parameter
name, so `f(x: 1)` may omit a default and labeled arguments may be supplied in
any order. `/` closes the positional-only zone; `*` opens the label-only zone;
`timeout seconds: Int` publishes `timeout` while the body reads `seconds`.
Expressions supplied by the caller run left to right; unbound defaults run in
declaration order. The same mapping applies to free functions, methods,
constructors, generic calls, and function values. `jet fmt` preserves labels as
written. The `api` lint group reports a public wrapper that only passes its
parameters and constants to a private worker (L2402) and more than four
required positional parameters (L2403), and `jet lint --api` lists both.
These and L2421 judge a
library's public API, so none reports a function in an entry file (one with
a written `run: fn` or top-level statements) or in a dedicated test file
(`#Test` items in a file under `Tests/` or `tests/`, or named `test.jet`,
`*_test.jet` or `*Test.jet`).

Bare arguments fill parameter slots left to right. Defaults then fill unbound
slots, and a final `...T` parameter packs the remaining tail. Types never reroute
a bound value. An imported candidate set must have exactly one successful
binding; two successes produce E0772 and require labels to disambiguate.

When two or more unlabeled positional arguments of a call form a crossed name
cycle across parameters of the same resolved type — such as `copy(dst, src)`
into `fn(src, dst)` or `rotate(b, c, a)` into `fn(a, b, c)` — the call is
rejected with E0773 (`Jet.CrossedArgumentNames`). Bare variable arguments
(including `^x`, `^^x`, `x.move()`, and `x.copy()`) participate; labeled
arguments opt out explicitly (`copy(src: dst, dst: src)`), positional-only
parameters (`/`) and unnamed function-type parameters are excluded, duplicating
one variable (`area(width, width)`) forms no cycle, and field projections
(`area(a.height, b.width)`) are not bare variable names. See
`Examples/Basics/CrossedArgumentNames.jet` and
`Examples/Basics/CrossedArgumentNames.out`.

Ranges are values. `a..b` is inclusive and `a..<b` is half-open; both are
`Range` values over `Int` that can be stored, passed, returned, looped, or used
as slice bounds. A range exposes `.start`, `.end`, and `.contains(value)`.
Literal range loops can lower directly to jumps without allocation. Bounds and
stride expressions evaluate once from left to right. A stride is a nonzero
`Int`, checked before the first pull; a zero stride is E0123. A minus stride
counts down: `a..b, -k` visits `a`, `a - k`, … while the value stays `>= b`,
so `10..0, -3` visits 10, 7, 4, 1. A loop whose ends are both written numbers
and whose step moves away from its end could never run; it is E0170, whose
fix adds the minus step (`10..1` becomes `10..1, -1`) or turns the step
around. Computed ends are never an error: `0..n - 1` with `n == 0` runs zero
times.

## Branching, results, and loops

`if` is Jet's one branching form. Its canonical multi-branch form is an ordered
arm table: `if subject == { … }` names a subject, while `if { … }` uses the
implicit subject for guard arms. A head can be a value, a structural pattern,
or any `Bool` expression; unrelated head forms may coexist. The first match or
true guard wins. Chained `else if` remains legal, but an arm table is the
preferred teaching form. Inside an arm table, `->` introduces a one-statement
arm or value; braces hold multiple statements and make a scope. Every other
`if`, `else` and `loop` body sits in braces, on one line or many:
`if ready { start() } else { wait() }`. A head followed by `->` and a body is
E0450, whose fix writes the braces. Arm tables can yield `()`; value
branches over an open subject require `else`, a closed subject's table names
every case instead (E0641), and all arm results unify. A value `if` gives one braced value per branch,
`size: if n > 9 { "big" } else { "small" }`, and needs its `else` (E0003).

`if subject == { head -> body }` compares a bare value head with the subject.
A range head `lo..hi` tests inclusive membership. The subject and both bounds
must be an ordered scalar type (`Int` or `Char`). Open `Int` and `Char` domains
still require `else`. `..=` and `step` are not arm-head syntax; an
inverted or empty band is E0316. Range heads are literals. A `distinct Int`
constraint likewise requires literal bounds because a runtime `Range` cannot
define a type.

An arm table may be written on one line, with its arms separated by commas and
an optional trailing comma: `if lookup(k) == { .Val(n) -> n, .None -> 0,
.Err(e) -> -1 }`. The comma is layout only: compact and expanded tables share
heads, patterns, exhaustiveness, ownership checks and control flow, and the
subject is evaluated once. The formatter keeps a table on one line when it was
written on one line, holds no comment and fits the width; otherwise each arm
takes its own line and the commas go. A fallible result is handled by the same
table over its `.Ok` and `.Err` cases (`.Val`, `.None` and `.Err` for an
optional result); there is no result-only handler form.

When the subject of `if subject == { … }` is computed (a call or a field
access, for example) and an arm needs to read its value, name it on the line
above (`decade: age /% 10; if decade == { … }`). `it` is an ordinary identifier
with no special meaning in tables or loops.

A header that holds one `<>` hole makes a hole table:
`if n % <> == 0 { 15 -> "FizzBuzz", 3 -> "Fizz", else -> "{n}" }`. Each arm
head is a candidate that fills the hole, so an arm reads as the header with
its candidate in place of `<>`, tried in order. The header is evaluated again
for each arm tried and never for an arm after the first match, and a candidate
that is never reached never runs. A group `(2 | 3)` tries its candidates in
turn. After a candidate, `&&` and `||` are ordinary operators
(`2 && ready || emergency` reads `(H[2] && ready) || emergency`), and a Bool
candidate is written in parentheses. A payload-free case (`.Green`) or `None`
fills the hole as a value. Since the header runs once per arm, it may not call
a function with an effect or one that changes a value it is given or is called
on (E0442); name the value on the line above and read the name, which the fix
does when the table starts its statement. A call that holds the `<>` can't be
named first, so its arms become plain tests. A pattern or range arm belongs in
a plain `if subject == {` table (E0948), and a header whose whole test is
`subject OP <>` is that plain table written with a needless hole (E0441). A
hole table used as a value needs a
final `else` (E0003), because its arms are tests rather than cases of one
type. A header holds exactly one `<>` (E0946); `_` is no hole (E0443), and
inside a `|>` step `<>` is the step's value, so a header there holds no hole
(E0444).

`#Through` before a match arm runs the next arm's body (or the `else`
body) after the arm's own: `#Through .Error -> page()` then
`.Warn -> log()`. The next body runs in a scope of its own, without either
arm's pattern bindings. `#Through` on the last arm is E1126; a next body that
reads a name its own arm's pattern binds is E1127; and `#Through` on an arm
that always leaves, or in a table that gives a value, is E1128. Markers are
never postfix: `#Through` or `#CatchAll` written after an arm's body, on its
line, is E1807.

Inside a generic function the subject may be a type parameter, making a
type table: `if T == { Int -> … Point -> … else -> … }`. Each arm names one
type, a list type as `[U8]`, and is checked with `T` read as that type, including in its result and
its `return`s. `else` sees only `T`'s bounds and is required (E0003), because
types are an open set. Matching is exact identity (a bare `2.5` is a
`Decimal`, not a `Float`): a repeated type is an unreachable arm (E0365) and
an unknown or non-type head is E0119. `if T == Int { … }` is the one-arm test,
and `#run` on either form changes nothing. Each instance keeps only its
own arm, so no run-time test remains. Over a union value, an arm may name a
member without binding it, as in `.Int -> …` (the same test as `.Int(_)`); a
union table stays exhaustive and needs no `else`.

A value of a union passes where a union holding all its members is expected:
as an argument, a return value, a struct field, an assignment or a list
element, `keep: fn(cell: Int | String) { store(cell) }` hands its value to
`store: fn(cell: Int | String | Bool)`, and each member keeps its payload as
its own case of the wider union. A union with a member the expected one lacks
is E0112. Only the value widens: a `^` parameter takes exactly its union type,
and a list, optional or other container of the smaller union is not one of the
larger.

A union member is the type itself, never its name: `geo.Point | map.Point`,
two types named `Point` from different modules, holds two members, and each
value keeps the member it was built as. An arm names the type its name names
in type position: `.Point` is the module's own `Point`
wherever one is in scope, and `.geo.Point(p)` names geo's through its module,
so every member has an arm. Only where the name names no type does a union
arm name the union's one member with that leaf (`.Point` over
`Int | geo.Point`). An arm whose name names two members (`.Point` over
`geo.Point | map.Point` with no `Point` in scope) or a type that is no member
is E0305, and its fix names each member's arm. An `else` over such a union is
E0641 like any other, and E0307's fix names each missing member's arm. An arm
spells a generic member's type arguments as type position does: over
`Box<Int> | Box<String>` the arms are `.Box<Int>(b)` and `.Box<String>(s)`
(`.geo.Box<Int>(b)` through a module), a table of both needs no `else`, and
the bare `.Box(b)`, which names both, is E0305. A member whose type has no
arm spelling, a list, map or optional (`[Int]` in `Int | [Int]`), is reached
by the table's `else`, which that member keeps free of E0641.

A union member may be a named case, written exactly as inside an enum:
`temp: Celsius(Float) | Fahrenheit(Float)`. Inside a union, `Name(T)` is a
named case and a bare name is always a type, so named cases mix with type
members (`Kelvin(Int) | String`). `.Celsius(21.5)` builds a case where the
union is expected, and `.Celsius(c) ->` matches it and binds its payload. A
named case carries exactly one payload; it can't reuse the name of a type
member of the same union, and one name can't carry two payload types (E0363).
A repeated case with the same payload is one case. Serialization of named
cases is not promised.

`loop` supports infinite, conditional, source, map-pair, and explicit-state
forms:

```jet
kept: [loop value in source, stride if keep(value) { value }]
keys: [loop (key, value) in source { key }]
loop ^i: init, i < limit {
    print(i)
    i += 1
}
```

The two-name form over a list or other indexed source always yields the index
and the item, as in `loop (i, row) in rows`; a map yields its key-value pair.
A brace head takes each item apart instead, with the pattern a binding
writes: `loop {package, name} in [{package: "a", name: "b"}]` binds `name` to
`"b"`, in either order, `loop { package: from, name: called } in deps` renames,
and `loop Dep{name, ..} in deps` takes each struct apart. A name that is no
member is E0313 and a count that differs from the tuple's is E0315. A paren
head whose first name is a member of the named-tuple items is E0182, because
that name would hold the index; the fix is the brace head. `loop {` followed
by a body stays the infinite loop: only an `in` after the matching `}` makes
the braces a head.

A collecting loop sits in the collection it fills: `[loop x in xs { x * 2 }]`
is the list of each body's value. Each accepted iteration yields one non-unit
value, the last line of the braced body. The eager result is a `List` in
iteration order; a guard or `skip` omits an item. Multiple source clauses
produce one flat list. An explicitly nested collecting loop preserves nesting.
A typed head holding one loop in place of its items builds that collection:
`Set<String>{loop w in words { w }}` a set, and
`[String: Int]{loop w in words { w: w.len() }}` a map, whose body ends in a
`key: value` entry (E0073 when it ends in none), a later key replacing an
earlier one. Items beside the loop are E0445. Lazy work uses
iterator adapters. Any other loop is a statement, and its body's value is
discarded; a discarded non-unit value earns the registered lint. Bind a
collecting loop with `:`, or use a write handle for an in-place update. A
value loop returns a final value only through `break value` or
`break(name, value)`; all exits unify. A collecting loop returns its partial
list and rejects payload breaks.
A collecting loop needs a finite source or explicit-state exhaustion edge;
bare infinite and condition-only headers are rejected with E0072.

`break` and `skip` are legal only inside loops (E0115). A loop may have an
ordinary-name label, `outer: loop … { … }`; `break(outer)`,
`break(outer, value)`, and `skip(outer)` target it from a nested loop. E0987
reports an out-of-scope label. E0988 teaches loop-name and `@` label forms,
rejects `^outer: loop`, and explains that a loop name is not a runtime value.
Normal explicit-state fallthrough and targeted `skip` run the afterthought once
and retest. Source fallthrough and targeted `skip` pull the stride and use the
final pull. `break`, `return`, propagated failure, and panic skip the target
afterthought; abandoning an inner loop runs no edge. Bare `skip` is control only
as a complete statement or `??`/`!!` fallback. `skip()`, `.skip()`, and
`skip: fn` remain ordinary identifier uses; a value named `skip` after `??`
needs parentheses: `value ?? (skip)`. `next` and `continue` are ordinary names
(`next: item + 1`); read where nothing of that name exists, each reports E0107
with the fix `skip`.

In an `if` or `loop` header, a typed literal head whose `{` touches it opens
the literal (`if Point{x: 1, y: 2} == p {`, `if a > I32{0} {`,
`loop word in [String]{"x", "y"} {`), while a `{` after a space opens the
body (`if x == Point {` compares with the value `Point`). `jet fmt` never
puts a space between a type and its `{`.

## Compile-time names and staged syntax

An immutable `:` binding asks for build-time evaluation as an optimization,
and `#run` forces it. A module-level `name: value`, such as
`MAX_RETRIES: 3` or `LIMIT: 6 * 7 + 1`, is always evaluated while building
and read as `MAX_RETRIES` like a literal. A value that reads
the outside world, or stops while building, is a build error (E0643). In a
block, an immutable `name: value` of Int arithmetic (`+`, `-`, `*`,
negation) over literals and other folded bindings holds its value from the
build on, at every optimization level; any other block value computes at run
time, where O1 and O2 may still fold it. They never fold a value whose
computation calls something the runtime answers from the running program
(a clock, the task, the process, its environment or its live and auth
stores): a build would bake its own process's answer. Nor do they fold a call
of a `#Memo` function, whose result store and `name.cache()` counts belong
to the running program, or a value that reads the task context, itself or
through any function it calls: it reads the running task's context there. A folded value is laid
out once as read-only data, as a module constant is, rather than built part by
part at each use. `NAME: #run value` at file
scope, and `lanes: #run calculate()` in a block, where names stay
snake_case, force evaluation of the single final expression
while building: a failure stops the build with E3010.
Names bound inside a `#run { … }` statement block stay readable after it.
A `#run` inside a larger value, such as a field of a literal or an argument,
is E0391: bind it as `name: #run value` first and use the name.
At file scope, `^name: value` bindings remain runtime module globals; they do
not require `#Persist`. `#Static NAME: value` requests a
stable-address static when the contract needs one, and `#Inline NAME:
value` copies the value into use sites. Without a marker, an
immutable constant whose value is a number, text, or a small record or enum
case of those is copied into its use sites; any other value (a list, map, or
larger record) is built once, every read borrows that one value in place, and
a use that must own it copies only the part it takes. `#Persist ^name: value`
additionally marks hot-reload state on a bare
binding, and `#Persist NAME: Shared{value}` on a module `Shared` holder.

`embed_file("path") -> String` embeds UTF-8 text, `embed_bytes("path") -> [U8]` embeds raw
bytes, and `find("glob") -> [String]` returns sorted relative paths. `find` accepts the
std-only glob forms `*`, `**`, `?`, `{a,b}`, and `[a-z]`. They are the sanctioned build-time
I/O operations inside a compile-time binding. Other compile-time evaluation
reaches no outside-world effect; it may read the task context (`Context.Read`,
which needs no grant), and there that context is the build's root context:
`context.thread` is 0, `context.deadline` is `None` and every key holds its
default. So `ROOT: #run root_thread()` keeps the build's thread 0, while a
module value written without `#run` that reads the context is E0643 (above):
the value it stored would be the build's context, not its reader's.
A path or glob is any `String` the comptime code computes: a literal, or a value such
as a path an earlier `find` returned. It resolves relative to the
embedding file, never absolute and never escaping the project with `..` (E0957, which
quotes a computed value that breaks the law). Sema judges a literal; the compiler judges
a computed value when the evaluation reaches the call, before it reads anything. Missing or unreadable
input, and non-UTF-8 input for `embed_file`, are E0955. Every embedded or matched file
records its SHA-256 in `.jet/lock`, and every `find`
its glob with the SHA-256 of its sorted matches, an empty match included. Each is an input of
the build identity: editing a file, or adding a file to or removing one from a glob, makes
a build that would reuse a stored binary rebuild instead, and `jet dev` rerun;
`jet build` stores no binary, as compile caches are off by default.
A Core library file embeds files beside it in the toolchain's Core tree. They
are part of the compiler, not of the program, so `.jet/lock` doesn't record them.
A path or glob spelled `toolchain:<path>` resolves against the toolchain tree the
compile takes Core from (`JET_TOOLCHAIN_ROOT`, else the nearest toolchain checkout),
held beneath that tree's root, with no built-in copy to fall back on.
Only the toolchain's own packages read it: the compiler workspace `Compiler/`, its
members, and the packages their path dependencies reach inside the tree. A file in any
other package, a file outside the tree, a Core file and a compile against the built-in
Core are E0945. Its `.jet/lock` row keeps the `toolchain:` name.

`#Dir("path")` is a folder as a value. The compiler reads the folder named by
the written string while it loads the file. The folder resolves by the same
path law, relative to the file and never absolute or through `..` (E0957). The
value is a named tuple with one field per file and one per subfolder. A
file's field holds the file's path from the file's own directory (`assets.hero`
is `"Assets/Hero.png"`), and a subfolder's field is a tuple of the same kind.
A field is the entry's name without the file's last extension, its words in
lower case joined by `_`: a run of characters that are no ASCII letter or digit
separates words, and so does a capital after a lower-case letter or digit
(`Boss Fight.json` and `BossFight.json` are `boss_fight`). Entries whose names start with `.` are no
fields, and neither is a subfolder that makes none. A field that would start
with a digit, be a keyword, be empty, or name two entries (`hero.png` beside
`hero.json`) is E0458, and so is a folder with no files. A missing or
unreadable folder, or a path that names a file, is E0955. Naming a file the
folder doesn't hold is the tuple's ordinary unknown member (E0302), so a
missing asset fails to compile. The value holds only names, never file bytes.
The folder is recorded like a `find` of `path/**`: the SHA-256 of its sorted
membership is a build input, so adding, removing or renaming a file rebuilds
the value and makes `jet dev` rebuild, on the native and web loops alike.

When a ratified feature has a staged diagnostic, unsupported syntax receives that
registered error and its milestone rather than a generic syntax failure. A spelling
with no ratified language rule is not silently accepted as a new feature: a
removed form gets only the ordinary parse or type error any unknown token, name
or type gets. Old Jet and foreign-syntax teaching remains paused until post-Epoch 6; active docs and fixtures use canonical syntax only.

## Data types and methods

Struct fields, enum cases, and the leaves of an enum variant group share one
separator rule: a `,` or a line break ends each entry, so `Point: struct { x:
Int, y: Int }` and `Mode: enum { Fast, Safe }` are the one-line forms of the
one-per-line bodies `jet fmt` prints. A `;` separates only statements and
items, so one between entries is E0373, whose edit writes the `,`.

Structs and enums carry data; methods attach behavior. A struct literal is
`Type{field: value}` or an expected-type-inferred `{field: value}`. Enum values
use `Type.Variant`; labeled payloads use `Type.Variant{label: value}` rather
than call parentheses, and a grouped leaf keeps its group in the head
(`Type.Group.Leaf{label: value}`). Every labeled field appears exactly once, in any order.
An update literal writes one or more changed fields, then one `...base` last:
`Config{port: 9090, ...base}` or `{max: 100, ...bounds}` builds a value of the
base's exact struct or record type whose other stored fields come from `base`,
evaluated once before the written fields; a base written first, alone, twice,
or for an enum case is E0303. The omitted fields move out of the base: a
temporary, a base whose last use is the literal, or `...base.move()` gives its
value up, and a base still in use is copied only where `...base.copy()` is
written (a later use is E0209). A type with its own Close keeps every field,
so its update literal is E0222. The literal is in the base's typestate, and
another module can't omit a `priv` field (E0605).
Pattern tests use `==`. Optional values use `T?`,
`Val(value)`, and `None`. `None` needs an expected optional type, such as a
return, field, or argument type; `Val(value)` uses that type to check its
payload, or infers the optional type from its payload when no type is expected.
`None` is not legal for a non-optional `T`. Generic
arguments use `Type<Args>`. Fresh hidden-state construction uses `Type.new(…)`.
A leading-dot call `.name(…)` calls the static method `name` of the type a
binding, return, field, or call argument expects, when that type determines
exactly one receiver; no method name is special, so `.new(…)` and
`.origin()` follow one rule. A `T?` slot looks on `T`, one level deep. The
call's value is checked against the slot like any call, and with no known
receiver the call is **E0356**, whose fix writes `Type.name(…)` (see
[Examples/Types/InferredStaticCall.jet](../../Examples/Types/InferredStaticCall.jet)).
Generic receiver arguments may
also be omitted from `Type.new(…)` when constructor inputs and expected type
force one answer; otherwise write `Type<Args>.new(…)`.

Struct and enum bodies may declare methods with `fn`; like every declaration a
method is public unless marked `priv`. A build-time method places `#run`
directly before `fn`.
Methods declared inside a generic struct share that struct's type-parameter
scope; Core's generic record methods use this form rather than generic `impl`
heads.

```jet
Circle: struct {
    radius: Float,

    area: fn(self) -> Float {
        3.14159 * self.radius * self.radius
    }
}

impl Circle {
    unit: fn() -> Circle {
        Circle{radius: 1.0}
    }
}
```

A static method named `new` is an ordinary static method: like any other, it
may return any type (see
[Examples/Types/StaticNew.jet](../../Examples/Types/StaticNew.jet)). A struct
with no fields whose body declares only static
functions, none of which takes or returns the struct, is the warning
**L0309** unless the struct has states, derives or an impl anywhere. No value
of such a struct carries anything, so the fix is a `name: module { … }`
holding the same functions.

`Type{ body }` is the one typed-literal head for every type: the
body uses the type's literal notation, such as elements for `[U8]{42, 0}` and
entries for `[String:Int]{"a": 1}`. A body of exactly one expression is decided
by its type. When the expression is a value of the head type, or one that a
parameter of that type accepts, the result is that whole value:
`[Int]{[1, 2, 3].map(fn(n) { n * 2 })}` is a three-element list, `[String:Int]{m}`
is the map `m`, and `Float{rows()}` widens an `Int` with the checked rule a
`Float` parameter applies, stopping with E3010 when the number has no exact
Float. Otherwise the head's notation applies, so `[[Int]]{xs}` is a one-element
list when `xs: [Int]`.

`self` is the receiver and follows the same access law as any parameter. In an
`^self` method, field assignment, compound assignment, and whole-receiver
replacement are legal. The same write in a read method is E0205. Calling a
write-receiver method needs a changeable receiver: on a `:` binding it is E0111,
on a read parameter E0205, and the error quotes the method's signature line.
Invoke an instance method as `circle.area()`, not `area(circle)`. Methods may
live in the type or in `impl Type { … }`; the type must be defined in the current
source module. Static methods omit `self`, as in `Circle.unit()`. A function
outside a type body or `impl`, an inline module's included, can't take `self`
(E0639): it has no receiver, so `self` would silently be an ordinary parameter.

Multiple construction shapes use distinctly named no-`self` statics such as
`Point.cartesian` and `Point.polar`. Overloading is rejected; a duplicate name
is E0105.

Fields and methods have separate namespaces: a struct
may declare a field and a method with the same name, while two fields or two
methods with one name are still E0105. A member read without parentheses,
`err.cause`, is the field; where a function type is expected, a type with both
makes the read E0950 (below). A member call, `err.cause()`, selects the method,
whether it is declared in the type, in an `impl`, by a trait or as an operator
hook; only a type with no such method lets the call reach a callable field.
A method the caller cannot see (E0605) or a call whose arguments do not fit it
(E0766 and the other argument errors) reports that method's error; it never
falls through to the field. Invoke a callable field that shares a method's name
explicitly as `value.field.call(args)`. Visibility, receiver access, effects
and ownership are checked on the member the call selects, on every tier.

```jet
Counter: struct {
    value: Int,
    step: fn(Int) -> Int,
    step: fn(self, amount: Int) -> Int { self.value + amount }
}

run: fn() {
    counter: Counter{value: 10, step: fn(n) { n * 2 }}
    print(counter.step(4))      // 14: the method
    print(counter.step.call(4)) // 8: the field
}
```

A method read without parentheses where a function type or an optional one is
expected — a call argument, a struct field, a list
element or a return value — is the method with its receiver bound:
`each(ids, crew.tell)` passes the lambda `fn(id) { crew.tell(id) }`, checked
against the expected type like any lambda, so the method's parameters,
result, error type and effects must fit it, and a generic method takes its
type arguments from it. The receiver is evaluated once, at the read: a name
or a field path of one is captured as a closure captures it, and any other
receiver (`hire("Lin").tell`) is computed there and kept. A bound value that
cannot keep a lent receiver is refused naming it, as the closure is (E0120
for `counter.bump` returned past the call that lent `counter`). A `^self`
method binds where its closure borrows or moves the receiver, as an argument
the call runs; stored or passed on over a copy of the receiver, its changes
would land on the copy, so it is E0924, as is a `^^self` method. Anywhere
else, a union with a function member included, the read is a forgotten call:
E0924, whose edit adds `()`. Where a function type is expected and the type
has both a field and a method of the name, the read is E0950, which offers
`fn(x) { value.name(x) }` for the method and `fn(x) { value.name.call(x) }` for
the field. A closure fits an optional function slot the same way:
`show(fn(n) { "#{n}" })` where `(fn(Int) -> String)?` is expected.

Enum `if subject == { … }` tables must be exhaustive, and they name
every case: an `else` over a closed set (an enum, `T?`, `T E!`, or a union) is
E0641, whose edit writes the cases the `else` stood for, or deletes an `else`
that can never run. A table whose arms are not all pattern tests of the subject
(a Bool or comparison arm), and a table over an open set (numbers, text,
structs), keep `else`.

Traits contain signatures and implementations contain behavior. Implement a trait
inside its type or with `impl Type.Trait { … }`; qualify a foreign type when the
module owns the implementation:

```jet
Shape: trait {
    area: fn(self) -> Float,
}

impl Circle.Shape {
    area: fn(self) -> Float { 3.14159 * self.radius * self.radius }
}
```

Outside a type body, `impl Shape { … }` on a trait names no type to implement
it for and is E0301.

A module that declares a trait may implement it for a built-in scalar or Core
math type (`impl Int.Named { … }`). The module owns the trait, and under the
orphan rule the owner of either the trait or the type may write the impl. An
`impl Int.Trait` for a trait the module does not declare is E0301; wrap the
built-in type in a type the module declares instead.

The same module may implement its trait for every value of a built-in shape:
`impl [T].Summary` for every list, `impl [T#N].Summary` for every fixed
array, `impl T?.Summary` for every optional and `impl [K: V].Summary` for
every map. Each position of the head is a new parameter name: inside the
methods `T`, `K` and `V` are the receiver's types and `N` is its length as an
`Int`. A head name that resolves to a type in scope, a repeated name or a
nested shape such as `[[T]]` is E0003. The head carries no bounds, so the
methods ask nothing of `T` that every type does not offer.

An impl of a generic type may apply only under conditions on the type's
parameters: `impl Pair<T: Priced>.Summary { … }` makes a
`Pair<T>` `Summary` only where `T` is `Priced`, and inside its methods `T` is
`Priced`. The head lists the type's parameters in their declared order, each
with its bounds (E0003 otherwise); a list with no bound at all is the plain
`impl Pair.Summary` spelled with parameters and is E0003 too. A call on a
`Pair<Int>`, or a `Pair<Int>` where a `Summary` bound is wanted, is E0905.
Inside a function with `U: Priced`, a `Pair<U>` meets the condition, because
the check reads `U`'s declared bounds. Two impls of one trait for one type
overlap and are E0908, conditions or not. A conditional impl stays outside
its type's body: a nested impl cannot state the bounds.

A trait name in type position, such as `[Shape]` or `f: fn(shape: Shape)`, means
dynamic dispatch with invisible boxing. A trait value prints, interpolates and
debug-prints as the concrete value it holds, so `print(shapes)` shows each
shape; it can be shown a way only when every type implementing the trait can.
A type arm over a trait value tests the type it holds and binds that value in
place, with no copy: `if shape == { .Square(q) -> q.side else -> 0 }`. The arm
names a type as type position names it (`.geo.Point(p)`), and that type must
implement the trait (E0305). A generic arm always spells its arguments
(`.Box<Int>(b)` and `.Box<String>(s)` test two instances); the bare `.Box(b)`
names no one type a trait value could hold, so it is E0305. A trait value may
hold any implementing type, so the table needs `else` (E0307).
Generic bounds use `f: fn<T: Bound>(…)` and `Pair: struct<T> { … }`. Inside
such a function `T.name(…)` calls a static method a bound declares (one
without `self`, such as `zero: fn() -> Self`): `Self` reads as `T`, and each
instance calls the implementation its concrete type has. Built-in
`Display`, `Equatable`, `Debug`, `Comparable`, `Encode`, and `Decode` derive
when every field qualifies. A
signed type marker opts one type in or out of one trait (`#Display`,
`#!Display`, `#Debug`, `#!Debug`, `#[!Debug, !Codable]`); no package-wide
switch exists, so each refusal sits on the type it governs. A hand-written
implementation wins over both. A list, fixed list, option or map is
`Display` when its elements are; for `#Error` types, satisfying a `Display`
bound requires an explicit `impl Display` so caller-facing error boundaries
never leak internal fields through structural auto-derivation.
`#Codable` requests both codec directions; `#Codable(only: .Encode)` and `#Codable(only: .Decode)` request one.

A trait takes type parameters as a struct does: `Holds: trait<T> { first:
fn(self) -> T }`. Each use names its arguments, and each set of arguments is
its own trait: `Holds<Int>` reads `T` as `Int`. A bound (`S: Holds<Int>`), an
impl (`impl Holds<Int> { … }` in a type body, `impl Scores.Holds<Int> { … }`
outside it) and a supertrait name one this way; the uses in the declaring
module make the traits. A bare `Holds`, an argument count that differs from
the declaration, and an argument naming a type parameter in scope are E0104:
each use names concrete types. A trait parameter takes no bound. Core's
operator traits keep their own form, `impl Mul(Float)`, which names the
right operand. An operator's meaning comes from the role its trait carries,
a case of jet_builtins' `RoleKind` written `#Builtin.Role(.Add)` on the
trait's declaration: `+` calls the trait that fills `Add`, `-`, `*` and `/`
those that fill `Sub`, `Mul` and `Div`, `==` and `!=` the one that fills
`Equal`, `<=>`, `<`, `>`, `<=` and `>=` the one that fills `Compare`, and
`a[k]` and `a[k] = v` those that fill `Index` and `IndexMut`. A library or
user type takes an operator by implementing that trait; the compiler finds
the trait through its role, never through its name.

Float and F32 are Comparable by IEEE 754 totalOrder (-NaN < -inf < ... <
-0.0 < +0.0 < ... < +inf < NaN): `<=>`, `.compare`, sorting, a list's `max` and
`min`, and a derived `compare` over a Float field all use it. The operators
`<`, `<=`, `>` and `>=` stay the IEEE comparisons, so `NaN < 1.0` is false. A
map or a function has no order, so an explicit `#Comparable` over a type that
holds one is E0905 at the marker.

A distinct type forwards the traits it names from its base:
`#[Comparable, Display] Score: distinct Int` orders and prints a `Score`
exactly as its `Int`. Its wire form needs no marker:
a distinct type whose base has a codec codes as that base value, as a field,
an element or a top-level value, and decodes through its own conversion, so a
range type refuses an out-of-range value as a decode error at its path.
`#!Codable` refuses it; a hand-written codec wins. Equality comes with every distinct
type whose base has it, and a distinct type is a map key or set element exactly
when its base is. A base without the named trait (`#Numeric` over a `String`)
is E0905 at the marker, naming the trait and the base. `jet inspect expand
--lens derive` shows the generated members as Jet source.

`#As` on one stored field lets the struct pass where that field's type is
expected, read as that field: with `Labeled: struct { #As at:
Point, label: String }`, a `Labeled` passes to a `Point` parameter as its `at`.
A value that already fits the expected type passes as itself. A second `#As`
field in one struct is E1129, and `#As` on a computed field is E1131.

### Encoding and validation

`Encode.encode(self) -> Dyn` and
`Decode.decode(tree: Dyn) -> Self [FieldError]!` are ordinary trait methods.
`Dyn.decode<T>()` is the public typed-dispatch path for primitive,
container, generated, and hand-written implementations. A built-in derive adds
typed Jet items beside the marked type and sends them through the same sema, IR builder,
and codegen path as hand-written members. JSON therefore compares the same
encoded bytes and decoded values for generated and hand-written codecs. A
trait's derive is an `impl Trait.Derive { expand: fn(target: Target) { … } }`
block: `#Trait` on a struct or enum requests it, and its template writes that
type's `Trait` impl. The template has no `self`, since a derive request
carries no data, and the block holds nothing else; the derive is as visible
as its trait, and `priv` or a marker before `impl` is refused (E0003). A
second `expand`, another member, or a template written with `self` is E0907.
The built-in `Equatable` and `Comparable` derives are Prelude blocks of the
same shape. A provider with no trait is a marker whose `expand` template holds
the generated members. A marker from another module is written through its
import alias (`#Labels.RemoteLabel`), so no separate orphan rule applies.
Jet has no `derive` or `derives` declaration word.

A value's codec is chosen in one place, strongest first. A hand-written
`impl Encode` or `impl Decode` wins over `#Codable`, either sign of a trait
marker, and the package default, and a marker beside it derives only the
direction it lacks. A field's marker wins over its type's
(`#Rename("amount_due")` over `#Rename(.Kebab)`), and the type's marker wins
over the derived field names. A typed decode collects every failure into
one `[FieldError]` list. Each `path` names the wire key that failed: the
field's key after renames, `[index]` for a list item, and in an enum the
variant's key and then its payload field (`shapes[1].Circle.radius`, or
`value` beside an internal tag). A variant the wire names reports its
payload's errors, not "no matching enum variant". `FieldError.under(segment,
result)` is the one framing step. Generated codecs frame each field with it,
and a hand-written codec frames each child it decodes. It consumes the
child's `Result`, so the decode it wraps does not propagate. Decoding from
text and from a parsed tree report the same list
(`Examples/Data/Serde/CodecOverridePrecedence.jet`,
`Examples/Data/Serde/CodecFieldErrors.jet`).

Validation is the Core `core.encoding.validate` library. A struct implements
`Validate` with `impl T.Validate { validate: fn(self) ValidationError! { … } }`,
usually built with `FieldChecks.over(self).check(condition, at: .field,
reason: "message")…finish()!`. Every failed check accumulates a `FieldError`
with its `path` and `reason` in `ValidationError.fields` rather than failing
fast. `at:` is a `KeyPath<T, F>`, so a name the struct does not declare is
the ordinary unknown-field error, a nested field is its chain (`at:
.ship_to.country` records the path `"ship_to.country"`, the same dotted path
decode reports for that field), and the trait's empty effect row rejects an
impure `validate` impl. A derived decoder runs `validate` on every value it
decodes and returns its fields through the same `[FieldError]` list;
hand-written codecs opt in explicitly. `FieldChecks.over(value)` used directly
checks a value against outside context, and `finish()` returns
`T ValidationError!` (`Examples/Data/Validate.jet`).

A rule a value keeps wherever it exists is written once with `#Check`:
`#Check(.end > .start, "ends after it starts")` above a struct reads the
whole value, `#Check(.len() > 0, "a guest is named")` before a field reads
that field, and `at: .field` reports a type rule at one field. The compiler
generates `impl T.Validate` from the rules, so `validate()` and every derived
decode run them and report each failing rule as a `FieldError` (a rule over
one field at that field). A written `impl T.Validate` beside `#Check` is
E2431, and a `#Check` that isn't a condition, a message and an optional
`at:` field is E2432.
A construction `T{…}` and a field write `x.field = v` of such a type must
keep the rules where they happen: the compiler proves each rule from the
literals written, the other fields' values, and the conditions of the `if`
arms around it. A rule it can't prove is E2434 (a construction) or E2433 (a
field write); a rule it proves false is E2435. Guard the construction with
a condition that implies the rules, or decode the value
(`Examples/Data/Check.jet`). A compiler-generated body (a decode, the
generated `validate`) builds the values it checks itself.

Every rule is one `Predicate<T>` value (`core.predicate`): an expression
written where a `Predicate<T>` is expected, such as `.floor > 1 && .beds >=
least`, is lifted to a value whose `test(row)` is the compiled function and
whose `source()` is the rule's canonical text, with each captured name kept
as a parameter. `Table.where(rule)` runs the rule in the database as SQL,
binding every captured value as a parameter, never splicing it into the
text; a rule the database can't run exactly (a call, a byte length) is
E2430 while building (`Examples/Data/TableWhere.jet`).

The rules a type publishes are these values too: each `#Check` rule, then
one `Range` rule per `Int(lo..hi)` field, each a `PredicateInfo` that
carries the rule, where it is written, the key path a failure is reported
at and its message; `T.reflect().predicates()` lists them. A function's
checked `#Pre` and `#Post` clauses are published the same way. Every
reader reads that one value. The prover and `jet prove --lens solver` take
a type's integer rules as facts about its fields. The generated `validate`
and every decode report a failure at its key path, which
`forms.action_validation` puts beside the field it names (`ship_to.country`
for a nested one). A `#Codable(published)` snapshot carries one
`check <path>: <source>` line per `#Check` rule. `web.openapi` gives each rule's JSON
Schema keywords (`minimum`, `maximum`, `minLength`, `maxLength`, `pattern`)
and the whole rule, with its message, under `x-jet-checks`.
`predicate.sql_check` writes the part of a rule a table can hold as a
`CHECK` constraint, and a `db` table of a record type is created with one
for each rule over its field columns, so the database refuses a raw write
that breaks it. A property test draws a struct's `Int` fields inside
the ranges its rules leave them, and a struct whose rules aren't integer
bounds on its `Int` fields is E0613 (`Examples/Data/Predicates.jet`).

### Computed fields, tags, and applied rules

`name: T -> expr` is an unmarked read-time formula over sibling fields. Put bare
`#Memo` immediately before the field to retain the result after its first read;
writes to stored dependencies invalidate it. A memoized field is read-only and
is not supplied in a `Type{ … }` literal. Arguments to bare `#Memo` are E0382.
See [`computed_field.jet`](../../Examples/Memory/ComputedField.jet).

A pure function marked `#Memo` retains completed results by its argument tuple
and the task context it can read (each field read as `context.<field>` and
each key read as `context.get(key)`, itself or through any function it calls),
each compared by its equality as an argument is. A key holds whether a
`#Context` block set it and the value set, since the default is the same on
every call. Where the compiler can't bound that reach (a call through a
function value, an unbounded trait or type-parameter dispatch, or an unknown
callee), the key holds every field and every key the program reads.
Every field the key can hold has an equality: `deadline`, `thread`,
`trace` (its frames), `logger` and `print` compare by value, and the
function value `on_stop` and the trait value `interaction` compare by
identity: the same value is the same handler or provider, as every read
inside one `#Context` block and every copy of it are, while one made again
(a lambda written twice, a struct converted to the trait again) is another.
A key's value compares the same way: by its type's equality, else by
identity for a function value or trait value. A function that can read a key
whose type is neither, such as a struct holding a function value, keeps no
results: its body runs on every call. `context.allocator` and
`context.scratch` are not in the key: they name where values are made, not
what they are.
`context.dir` and `context.env` read the process environment (`Env`), so a
`#Memo` function never reaches them (E0938).
Its default bound is 128 entries; `#Memo(bound: none)` makes it unbounded,
and `jet audit retention` lists each such cache.
`name.cache()` reads hits, misses, size, and bound from that same result store,
including before the first call. The shared Prelude owns eviction and counters;
emitters only marshal the checked function identity, argument key, and bound.
A `#Memo` function cannot read or write changeable module state, directly or
through any function it calls (E0938), so changing a global never makes cached
results stale. Under `jet test`, every `#Memo` cache clears between tests so
hits, misses, and entries do not leak across tests.

`#EveryField(of: T)` on a function or method is a repeatable compile-time check
marker that refuses the declaration when its body never directly reads one or
more stored fields of struct `T` (E0972). Computed fields (`name: T -> expr`)
are not stored fields and are not required. Direct owner-matched reads count,
including field accesses (`x.f`), optional field accesses (`x?.f`), compound
assignments (`x.f += v`), non-wildcard struct destructuring (`T{f}` /
`T{f: local}`), and struct patterns; plain writes (`x.f = v`), `..` rest
patterns, `f: _` discards, method calls on `x`, and passing `x` whole to
another function (including `print(x)` and `x.copy()`) do not count. `of:`
resolves through type aliases and supports generic struct heads (`Box`) or
instantiations (`Box<Int>`, matching concrete type arguments). Naming a
non-struct type, a struct with private stored fields inaccessible in the
function's module, or repeating the same struct on one function is E0974.
Optional `except: [.cache, ...]` accepts a list of leading-dot key-path
selectors naming direct stored fields of `T` to skip deliberately; naming a
nonexistent, deleted, computed, nested, non-selector, or duplicate entry in
`except:` is E0976. Direct key-path reads (`x[.f]`) count as reads of `f`. See
[`EveryField.jet`](../../Examples/Types/EveryField.jet).

A value tag is a field-less struct whose `impl Marker` block names
`sites: [.TypeUse, .Expression]`; it declares an erased dataflow fact and its policy. Its
denials are its own `#FX(!…)` row, which is required, names at least one
destination and holds no ceiling entry (E0734):

```jet
#FX(!Net)
Audited: struct {
    impl Marker {
        sites: [.TypeUse, .Expression],
        from: [Net]
    }
}
```

`from` is optional and lists the effects or functions whose results carry the
tag; an unknown `#FX(!…)` destination or `from` entry is E0735. Direct `#Name`
tags attach to values, fields, parameters, and returns. `#Scrub(Name)` removes
exactly that tag. Tags have no fields or methods: a field or method in a tag
struct is E0732, and using a tag where dispatch or method attachment is
expected is E0731. Tag names are PascalCase. Prelude declares `Input`, `PII`,
`Secret`, and `Credential` as tag structs.

A package adds a taint kind the same way, with no compiler edit: its tag
struct's `#FX(!…)` row names the kind's sinks and its `from` row the kind's
sources, a function path written as the package's own module names it. A
value a dependent gets from such a source carries the tag, and a sink the
row denies refuses it in the dependent too (E0721), though the dependent never
names the tag. A health-data package's `#FX(!Net, !Exec) PHI` with
`from: [read_record]` makes `phi.read_record(7)` in an importing package a
`PHI` value that `process.cmd` refuses.

A `Credential` value passed to a call is E0722 when the callee's declaration
says the call writes it out: its effect row names `Log` or `IO`, or it is a
`to_string`/`to_bytes` form over an `Encode`-bounded or `Dyn` value. Core
functions and a program's own get the same rule from their declarations. The
destinations a Core call offers `#FX(!…)` denials and `from` sources are the
effects its declaration writes.

A tag's `impl Marker` block may also write `timing: .Free | .Fixed` and
`protects: .Secrecy | .Integrity` (core.compiler.lang `TagTiming`,
`TagProtects`). A `.Fixed` value must not decide a branch, an index, a
division or anything else whose timing would show it (E0737), must not be held
in an `Int` or a `Float` (E0738), and must not reach checked arithmetic
(E0739); a branch on one whose arms are total is masked instead.
[Constant-time values](Reference/constant-time.md) gives the whole contract:
masking, tags inside types and across calls, the compiler's checks of the IR
and of the selected code on every target, and host admission (E0744).

`#Rule` or `#[A, B]` applies a rule on the line before a declaration. Block
markers use PascalCase and parenthesized arguments when needed. An explicit empty
effect row is `-[]>`. Compile-time demand uses the prefix `@`; `$` is not an
alias.

A declaration may instead write its markers inside its body, one per line, as
`#X: value` (or bare `#!X` to opt out): anywhere directly in the body of a
struct, enum, trait, impl, module, or function. `#X: true` applies `#X` with no
arguments, `#!X` opts out (`#X: false` is E0900 with a fix rewriting it to
`#!X`), `#X: v` passes one name path, string, or number, and
`#X: (args)` passes any other argument list; any other value is E0943, and a
required Bool argument is written `#X: (true)` (E0943). The line is the same
marker as `#X(args)` above the declaration, checked at the same site; type
facts such as `reflect().layout` apply once the whole body is read, and a function's
value line may come before its marker lines. One declaration writes its whole
set in one place: markers above and inside together are E0942, whose fix
moves the set above. A line inside a nested block or a lambda body, and a
marker that decides how a function body is read (`#FFI`, `#Import(c)`), are
E0355. `jet fix --markers inside FILE` and `jet fix --markers above FILE` move
every declaration's set, and an editor offers both moves on the declaration
under the cursor. `jet fmt` keeps the placement and prints one simple argument
without parentheses; a module's markers above it go on its `module` line,
since a lone `#Policy(…)` line is the file's policy. Markers above or inside a trait, impl, or module attach to
that declaration's own site (`.Trait`, `.Impl`, `.Module`); `#FX` is the
Prelude marker accepted on `.Trait` (capping every implementation of the trait),
while other Prelude markers on a trait are E0355.

`#Off <stmt>` parses and type-checks one statement but emits no code in any
build. `#Off(.Release) <stmt>` type-checks in every build and is erased only in
release builds (the `release` and `hardened` profiles); the condition menu is
closed. Two `#Off` forms on one statement are E0344. Names
introduced inside either form are scoped to that marker body.
The registered build-profile fact is `#build.profile`, read through the compiler
value `#build`.

`#Meta(category: "Movement", tunable)` attaches checked tooling facts to a
binding, top-level const, or function. `category` is a non-empty plain string
literal and `tunable` is a bare flag. The marker emits no code and changes no
runtime behavior.

### Target selection and build-time embedding

`#Target(OS.Linux | MacOS | Windows)` gates an `impl` to a native operating
system. `jet build --target <triple>` emits only matching implementations and
uses the host OS by default. Ungated code can select the surviving implementation
with the compiler-known switch

```jet
#if #build.target.os == {
    .Linux -> print("Linux")
    .MacOS -> print("macOS")
    .Windows -> print("Windows")
    .Web | .Wasm | .Freestanding -> print("no native OS")
}
```

The switch folds before target-gating checks. Arms must name every OS, one OS
or an or-pattern of them per arm (E-OSTARGET-DISPATCH-EXHAUSTIVE); `OS` is a
closed set, so an `else` arm is E0641. The subject must be `#build.target.os`
(E-OSTARGET-BUILD-CONTEXT), and arm heads must be OS variants, each named once
(E-OSTARGET-DISPATCH-ARM).

`#build.target.*` always names the machine the build is for. The machine
running the build is `#build.host.os` (`Linux`, `MacOS` or `Windows`) and
`#build.host.arch` (`x86_64`, `aarch64`), read the same way by a `#run` value,
a `build: fn` and a build action's arguments; a Linux x86-64 web build reads
`Linux`, `x86_64` and `Web`. A Core call made while building acts on the
machine running it: `sys.name()` in a `#run` value answers the build machine's
OS and `files.list_dir` reads its disk. Build outputs (`b.add_executable`,
`b.add_install`, `b.action` outputs) follow the target, and Core never reads
`#build.host.*` (E0302). The host facts enter the package's cache key, so a
build on another machine never reuses a prepared value.

The target's widths come from one table in the compiler, keyed on the
triple's architecture. `#build.target.layout.pointer_bytes` is the size of a
pointer and of C's `size_t`, 4 or 8, `#build.target.layout.pointer_bits` and
`word_bits` the same width in bits, and `#build.target.layout.usize_max` the
largest `size_t`, the Int 2^(8 × pointer_bytes) − 1. No width is guessed: a
triple whose architecture the table does not list, or whose C ABI is narrower
than its architecture's (x32, ILP32), is refused at target selection (E3302).
`core.mem.CSize` is a `size_t` of the selected target, with the same size and
alignment, 4 or 8. It is opaque: `CSize.from_int(value)` makes one, or gives the
error `U64.from_int` gives for a value below 0 or above `usize_max`, and
`Int.from_csize(size)` reads it back exactly. A CSize has equality and no
arithmetic, order, literal, text form or codec. A native provider declares C's
`size_t` as CSize, and the Core function that calls it takes and returns Int,
converting once at that edge.
Counts a program reads from text, such as a `core.db.sql` LIMIT or ORDER BY
column number, are exact Ints, so they mean the same on every target.

Inside an `@` binding, `embed_file`, `embed_bytes`, and `find` are the only
sanctioned build-time file operations. Their path, hash, and purity rules are
defined in the compile-time section above.

### Published schemas and migrations

`#Codable(published) Name: struct { … }` marks a public record whose field layout is
snapshotted under `.jet/cache/schema/`. A later project build compares the
current shape with that snapshot by field name, ignoring order. A breaking shape
change is E0910 unless a migration declares it. A migration is a library DSL,
`Migration` from `core.encoding.migration`: its first line names the record it
migrates, and each further line is one of four steps:

```jet
use core.encoding.migration.[Migration]

UserRecordHistory: Migration{
    record UserRecord
    rename name -> display_name
    remove legacy_id
    add verified: Bool = false
    change price: Int -> Usd via { fn(c) { Usd.from_int(c) } }
}
```

`rename` targets an existing field of the same type. `change` resolves its
converter in order: inline `via { … }`, an in-scope `impl New.From(Old)`, then an
E0910 asking for one. `add` supplies the value for old records. There is no
`reorder` step because field order is not a breaking shape change. `drop`
and `reorder`, and other unknown verbs, teach E0911. A step that contradicts
the real shape is itself an E0910-family error. A single-file run accepts the
marker but enforces the comparison only when a project snapshot exists.

`jet inspect schema status` lists snapshotted published types, their pinned
version, and fields, and flags pending E0910 changes. `jet inspect schema squash
--before <ver>` rewrites snapshots to the current struct shape, records the
squash boundary, and changes only `.jet/cache/schema/`. There is no
`jet inspect schema check`; the E0910 from `jet build` is the CI gate.

Typed `decode<T>` is the one codec contract and returns `T [FieldError]!` (or
`[T] [FieldError]!` for CSV). Schema migration is silent inside that call; it
has no second decoder or migration-report result.

For a concrete `#Codable(published)` type that derives `Decode` and has
migrations, decode first tries the current shape. If that fails, it compares the
wire key set (after any field `#Rename` and type `#Rename(.Case)` treatment) with historical shapes
from newest to oldest, rewrites the first match forward in source order, and
decodes the current shape. The `rename` step moves a
key, `remove` drops it, `add` evaluates its default, and `change` decodes,
converts, and re-encodes the old field; an old value that does not decode
fails the call with that field's errors. A converter
and an `add` default are ordinary Jet expressions checked and lowered through
the normal pipeline. If no shape matches, the original decode error is
returned. Types with no migration pay no chain cost, and CSV applies the
chain per row.

### Struct layout

A struct without `#Layout` is laid out by the compiler: its stored fields take
offsets by descending alignment (declaration order among equals), each at its
own alignment, and the struct rounds up to a multiple of 8 bytes, so
`{U8, Int, U8, Int, U8}` takes 24 bytes. `T.reflect().layout` reports the size,
alignment, stride and offsets the compiler chose for the target being built,
with guarantee `none`: the numbers are values compile-time
code may read and branch on, but a later compiler or another target may place
the type otherwise. A record member (`{x: U8, y: Int}`) is its members inline
in their written order, each at its own alignment, rounded up to a multiple of
8 bytes. An enum without `#Layout` reports its own bytes and each case's offset
the same way, and a distinct type its base's bytes. The compiler places the
bytes with the same computation it reports, so a reported offset or size is
where the compiled program keeps the field. A C
declaration that follows them, with explicit padding fields, takes such a
struct by reference: an `#Import` C function with a `^T` parameter receives the
address of the value's own bytes when every field is a machine integer, float,
`Bool`, or such a struct.

`#Layout(c)` before a struct requests C layout and preserves field order for
foreign sharing. Growable fields (`[T]`, `[K:V]`, and `String`) are rejected with
E1104 because they have no stable C layout; fixed arrays `[T#N]` are allowed.
A second argument `align(N)` sets the struct's alignment to `N` bytes, a
positive power of two that both the selected target profile and the portable
baseline support (`align(#build.cpu.cache_line)` is allowed);
`align(target, N)` checks `N` against the selected target profile alone.

`#Layout(columnar)` before a struct stores every `[T]` of it one column per
field, with the same logical list API as an array of structs, which also
serializes identically. Building, indexed reads, field reads and `loop` work
as on any list. Slicing, writing through `xs[i]` or `xs[i].field`, and any list
method other than `len`, `is_empty` and `push` report E1108. The
per-container prefix `columnar [T]` is E1107. Any other `#Layout`
argument on a struct is E1105, including the reserved `packed` and a
first-argument `align`.

### Enum backing

`#Layout(U8)` before a payload-free enum names the integer type that backs its
case numbers: `U8`, `I8`, `U16`, `I16`, `U32`, `I32`, `U64`, or `I64`. A case's number is its written integer literal
(`Load = 16`, `Low = -1`), or one more than the case before it; the first
case counts from 0. The enum gains `case.to_int() -> Int` and
`E.from_int(value: Int) -> E Err!`, which returns the case with that number,
an error saying the backing type can't hold the number (300 for a `U8`
backing), or an error naming a number the backing holds but no case has. An enum that declares its own `to_int` or `from_int`
keeps it. An `Int` never becomes an enum case on its own: passing an `Int`
where an `E` is wanted is a type error.

```jet
#Layout(U8)
Opcode: enum {
    Nop,
    Load = 16,
    Store,
}

op: Opcode.from_int(17) !! return
print(op.to_int())
```

A case with a payload is E1120, a number the backing type can't hold is E1121,
two cases with one number are E1122, and a case number that is not an integer
literal is E0035. `#Layout(U8)` on a struct is E1105; `#Layout(c, U8)` remains
the C ABI tag width of a `#Layout(c)` enum.

`#Specified` on a numbered enum (`#Layout(U8)` … or `#Layout(c)`) makes every
case state its number, so adding or moving a case renumbers no other: `#[Specified, Layout(U8)] Op: enum { Add = 1, Sub = 2 }`. A
case without a number is E1124, and `#Specified` on a struct or on an enum
whose cases have no numbers is E1125.

A `Set<E>` over an enum of 1 to 64 cases with no payloads and no type
parameters is stored as one `U64` word. Case i is bit i in
declaration order; a `#Specified` enum's cases are their own values, so C
flags cross unchanged, and a value that is not one bit is E1132.
`perms.bits()` reads the word (`Set.from([Perm.Read, Perm.Write]).bits() ==
3`), and `Set<Perm>.from_bits(n)` gives `Set<Perm>?`, None when `n` has a bit
no case stands for. Either on a Set that is not stored as bits is E1133.
Set's other methods are the same on every element type.

### Enum shared fields

An `enum` may declare fields shared by every case at the top of its body, before
the first case or case group. Shared fields support optional default values
(`source: String{"ui"}`) and `priv` visibility, using the same syntax as struct
fields. Cases carrying data in a shared-field enum use named fields (either
`Click{x: Int, y: Int}` or `Click(x: Int, y: Int)`):

```jet
Event: enum {
    at: Int,
    source: String{"ui"},

    Click{x: Int, y: Int},
    Key{code: Int},
    Ping,
}
```

- **Declaration order:** Every shared field must appear before the first case or
  case group (E0003). Shared field names must be unique and must not collide
  with any case's field names (E0105). Positional single-payload cases are
  refused on enums with shared fields (E0303). `#Layout(U8)`-style backing,
  `#Layout(c)`, `#Specified` (E1120), and bitset `Set<E>` (E1133) do not apply
  to enums with shared fields.
- **Construction:** Constructing any case supplies all required shared fields
  and case fields by name (`Event.Click{at: 10, x: 4, y: 8}`,
  `Event.Ping{at: 20}`). Shared fields with defaults may be omitted; a unit case
  whose shared fields all have defaults may omit `{}`.
- **Direct field access & single-load layout:** Shared fields are laid out at
  fixed offsets immediately after the enum's discriminant word, ahead of every
  case's payload. Reading `e.at` compiles to a single unconditional load with no
  variant branch or tag check. Mutating `e.at = next` or passing `^e.at`
  preserves value semantics (copy-on-write on shared boxes) and writes directly
  at the fixed offset.
- **Pattern matching:** Named patterns match across both shared and case fields
  (`.Click{at, x, y}`, `.Click{x, y, ..}`, `.Ping{at}`). Leaving out a field
  without `..` is E0326. A bare unit case pattern (`.Ping`) matches without
  binding shared fields.
- **Reflection & derives:** `T.reflect().fields` lists the enum's shared fields
  while `T.reflect().cases` lists its cases. Derived `Equatable`, `Comparable`,
  `Debug`, and `Display` include shared fields automatically.

## Fixed-size lists

`[T#N]` refines a list to exactly `N` elements of type `T`. Destructuring must
use exactly `N` names. When `N` is a literal and `T` is plain data (`Bool`,
`Char`, `Float`, `Float32`, a fixed-width integer, or a struct, tuple or fixed
list of those), code generation stores the `N` elements inline, with no heap
storage; any other `[T#N]` has the list representation of `[T]`. Either
way a fixed list is a value: assignment and a by-value parameter copy its
elements, and a `^` parameter writes the caller's.

```ebnf
type_fixed_list = "[" type "#" int_literal "]" ;
```

```jet
result: [Int#3]{2, 4, 6}
[a, b, c]: result
```

`[T#N].filled(value)` is a fixed list of `N` copies of `value`, which is
evaluated once: `slots: [Int?#3].filled(None)`. Only a value that can be
copied fills slots; `filled` on a value with cleanup, such as an open file,
is **E0211**, and the fix is `from_fn`.

`[T#N].from_fn(make)` calls `make(0)`, `make(1)`, … `make(N - 1)` in order,
once each, and keeps each result in its slot: `[Int#4].from_fn(i -> i * 2)`
is `[0, 2, 4, 6]`, and `[T#0].from_fn(make)` never calls `make`. When `make`
can fail (`fn(Int) -> T E!`), `from_fn` is `[T#N] E!`: the first `Err` stops
it, the slots already made are dropped once, newest first, and that `Err` is
the result.

A list type with no length has no static methods. `[Int?].filled(3, None)`
is **E0311**, and the fix is the list literal `[Int?]{…}` or the fixed list
`[Int?#N].filled(value)`.

When `T` is a number type and `N` is a literal, `[T#N]` takes the operators
`+ - * / /% % %% pow`, and for integer `T` also `& | ~ << >>`, slot by slot,
with another `[T#N]` or with one value of type `T` on either side, and unary
`-` and (for integers) `~`. `a + b` means
`[T#N]{a[0] + b[0], …, a[N-1] + b[N-1]}` with each operand evaluated once, so
each slot keeps the scalar operator's meaning, including its overflow and
zero-divisor stops and `Int / Int` making a Fraction. A number literal beside
the array is read as an element. `==` and `!=` still compare whole lists. Two
arrays of different lengths or element types, or a value that is not an
element, are **E0446**.

```jet
gains: [Float#3]{0.5, 1.0, 2.0}
print(gains * 2 + gains)  // [1.5, 3.0, 6.0]
```

A `[T#N]` with `N` from 1 to 4, and every Core vector and lane type (`Vec3`,
`F32x4`, `I32x4`, `U8x16`, …), takes swizzles: `.x .y .z .w` and `.r .g .b .a`
name its first four slots, up to four letters of one set at a time. One letter
reads or writes that slot. Several read those slots in order, repeats allowed
(`a.wzyx`, `a.xxyy`), and write them in one statement (`a.yw = …` or
`a.xy += …`). A vector type's own result type applies (`v.zyx` on `Vec3` is a
`Vec3`, `F32x4.xy` a `Vec2`); otherwise several slots read as `[T#K]`. A
letter past the slots is **E3110**, and a write that names one slot twice is
**E3111**.

```jet
^rgba: [U8#4]{255, 128, 0, 255}
print(rgba.bgr)  // [0, 128, 255]
rgba.a = 0
```

A wrong destructuring count is **E0963**. `push`, `pop`, `insert`, `remove`,
and `clear` on a fixed-size list are **E0964**. A literal index outside
`0..N-1` is **E0965**. A proven `distinct Int(lo..hi)` or sized-integer
interval may index without a runtime bounds check when `lo >= 0` and `hi < N`.
An immutable integer name whose interval is known keeps, after a guard of the
form `if i >= N { return }` (also `>`, `<`, `<=`, the mirrored forms and
`a || b`, with an integer literal or a fixed-size list's `.len()` as the
bound, and any exit: `return`, `break`, `skip`, a diverging call), only the
part of its interval that the guard lets through, for the rest of the block:

```jet
channel: Int{byte}
if channel >= channels.len() { return Err("bad channel") }
channels[channel] += U64{1}
```
Finally, `[T#N]` widens to `[T]`; the length fact is erased at that coercion.

### State lists (`States{…}`)

A struct or enum lists its states, and the moves between them, once in a
`States{…}` member of its body. `States` is Core's DSL type (`core.states`):
its `parse` reads the body before the program runs, and sema lowers what it
reads into the owner's state list, which the typestate checks read.

```jet
Order: struct {
    States{
        Draft -> Confirmed, Canceled
        Confirmed -> Shipped, Canceled
        Shipped
        Canceled
        Open: Draft | Confirmed
    }

    id: Int,

    start: fn(id: Int) -> Order.Draft { Order{id: id} }

    confirm: fn(self: ^^Order.Draft) -> Order.Confirmed { self }

    cancel: fn(self: ^^Order.Open) -> Order.Canceled { self }
}
```

**Site and head.** The member sits in the body of a named struct or enum, at
most once (a second one is E0168), and an empty body is E0169. `States` opens
the member only when it touches its `{`, as every DSL head does; `States {`
with a space is E3631, whose edit deletes the space, and it is never read as
an enum case, a case group or a field. `States` must resolve to Core's
`States`: in a module that declares or imports another `States`, the member is
E3633. A `States{…}` member in an impl, trait, module body or anonymous shape,
or at file top level, is E0158. Anywhere a value goes, `States{…}` is an
ordinary DSL literal: it builds a `States` value whose `shape` holds the
states, arrows and groups the body lists, and it declares no states.

**Body.** Each entry is a state (`Shipped`), a state with its moves
(`Draft -> Confirmed, Canceled`; after `->`, commas join the targets until the
line ends), or a named group (`Open: Draft | Confirmed`). Entries are separated
by line ends, `,` or `;`, and `//` starts a comment. A body that does not
follow this grammar is E3632 at the byte that broke it. A state declared twice,
or a group named like a state, is E0166, and an arrow or group naming a state
the list does not declare is E0151. In a struct, a state that shares a name with a field or method is
E0167.

**Partial results.** A body with syntax errors still declares every entry it
read, so one typo reports once and `Order.Draft` still resolves. A body whose
reading stopped without a state list is E3634; its owner then has no states,
and its state types report nothing further.

**State types.** `Order.Draft` is an `Order` known to be in `Draft`; a set is
`Order.Draft | Order.Confirmed`, and a group (`Order.Open`) is the set it
names. A plain `Order` is any state. A state type naming no state of its owner
is E0151, and passing a value in a state the parameter does not accept is
E0150. A function whose first parameter and result name states of one owner is
a move, and each change of state it allows must be an arrow of the list
(E0174); staying in one state is not a move. A function whose result names a
state and whose first parameter does not is an entry. When a list has entries,
a state no entry reaches is the warning L0153. Struct states are compile-time
facts and erase in codegen.

**Enum owners.** In an enum, the states are its cases, with their data, and
the list names only cases (E0151 otherwise, with the nearest case as a
suggestion):

```jet
Door: enum {
    Shut,
    Open,
    Locked(code: Int),

    States{
        Shut -> Open, Locked
        Open -> Shut
        Locked -> Shut
    }

    lock: fn(self: Door.Shut, code: Int) -> Door.Locked { .Locked(code: code) }
}
```

A match on a `Door` narrows it, so `door` is a `Door.Shut` inside the
`.Shut` arm.

**Generic owners.** A generic struct or enum (`Shelf: struct<T> { States{
Empty -> Stocked } … }`) declares its list the same way, and
`Shelf.reflect().states` and `Shelf<Int>.reflect().states` read it. Its
state types have no spelling yet: `Shelf.Empty` in a type position is E0104,
because `Shelf<T>` needs its type arguments, and `Shelf<Int>.Empty` does not
parse.

**Reflection.** `T.reflect().states` reads, at compile time, each state of a
struct or enum owner in declaration order as a `StateInfo`: its `name`, its
`path` (a `StateRef` whose own `path` is `Order.State.Draft`), whether it is
`terminal` (no arrow leaves it)
and whether it is `reachable` from an entry (`None` when the list has no
entry). `T.reflect().transitions` reads the entries and moves the owner's
methods make, each a `TransitionInfo` with its `operation`, `from` (`_` for an
entry) and `to`. Groups are not part of either read. A fact read is
compile-time only, so a program binds it with `#run`
(`ORDER_STATES: #run Order.reflect().states`) and reads that constant at run
time.

### Number parameters

A type or function may take a compile-time `Int` as a generic parameter,
declared `<N: Int>`: a parameter bounded by exactly the core `Int` is a
number, not a type. Each number is its own instance: `Packet<4>` and
`Packet<2>` are two types, laid out and named apart. An argument is an
integer literal or a constant (`Packet<SIZE>`), or a number parameter in
scope (`Packet<N>`). Inside the declaration, `[T#N]` takes the instance's
length and `N` reads as an `Int`; an index into such a list is
bounds-checked at run time, per instance. Methods and trait impls of the
type resolve on every instance (`Inline<2>` meets a `Store` bound its
`impl Store` declares).
A call infers `N` from its arguments' types.

```jet
Packet: struct<N: Int> {
    data: [U8#N],
}

size_of: fn<N: Int>(packet: Packet<N>) -> Int { N }
```

Only `Int` makes a number parameter; any other bound declares a type
parameter.

The number types are such instances. The prelude
declares each number family once: `Signed<bits>` and `Unsigned<bits>` for
whole numbers, `IEEE<exponent, fraction>` for binary floats. A family has
only its standard sizes, each with a familiar name: `Signed<8>` through
`Signed<64>` are `I8` through `I64`, `Unsigned<8>` through `Unsigned<64>`
are `U8` through `U64`, `IEEE<8, 23>` is `F32` and `IEEE<11, 52>` is `F64`,
which is `Float`. A size and its name are one type, and reports use the
name: a mismatch with `Unsigned<8>` says `U8`. Any other size, such as
`Unsigned<24>`, is E0314; a narrower set of values is a range type such as
`Int(0..127)`. The family names resolve like any other name: a program that
declares or imports its own `Signed` means its own type wherever it writes
`Signed<8>`. The size names are the prelude's aliases (`U8: Unsigned<8>`),
so they too give way to a file's own binding: a file that declares or
imports a `U8`, or names a type parameter `U8`, means that type by `U8`. A
program's own alias of a size (`Byte: Unsigned<8>`) is that size, with its
constants, statics and literal: `Byte.MAX`, `Byte{7}`.

An impl of a family is that family's one definition for every size:
`impl Signed.Roundable { … }` is the impl of `I8` through `I64`, and
`impl IEEE.Roundable { … }` that of `F32` and `Float`. Inside it, `Self` is
each size in turn, so `-> Self` returns an `I16` from the `I16` impl and
`Self{x}` makes one. A program that declares or imports its own `Signed`
implements its own type by `impl Signed.…`.

## Closures and function values

A lambda is `fn(params) { body }`: the `fn` keyword, its parameters and a
braced body whose last value is the result. A lambda passed where a function
type is expected may leave out the parameter types and result that the
expected type fixes. With no expected type, omitted parameter annotations
report **E0801**.
A passed lambda may still write its result (`xs.map(fn(x: Int) -> Int { x * 2 })`).
Where the callee takes its result type from the callback, as `map` and
`fold`'s step do, the written result is that type. The body must give back
the written result (**E0113**), and the callee checks it as it checks an
inferred one.
A lambda stored where no type is expected writes its result as a named
function does. With no written result it returns nothing,
so a value its body ends in is thrown away (tidy error **L0508**).
A stored lambda keeps the failure contract proved by its own body, whether or
not it writes a result. A body with no failure has a `Never` failure rail. A
same-named file function cannot supply the local binding's call or failure
contract.
Name resolution is lexical for calls as well as value reads: a non-callable
local also shadows a same-named file function and calling it reports **E0803**.
Use an explicit module-qualified call to select a declared function while
keeping a same-named local value in scope.

```jet
square: fn(n: Int) -> Int { n * n }
increment: fn(n: Int) -> Int {
    n + 1
}
show: fn(n: Int) { print(n) }
```

`->` is the callable and control arrow. A named function or method has exactly
one arrow after its inputs, `->` or an effect ceiling `-[Effect]>` / `-[]>`,
followed by its optional result type and then a braced body:
`f: fn() -> T { expr }`. A unit or unit-fallible callable keeps a bare braced
body. A result type touching its brace ends there and the brace opens the body:
`sq: fn(n: Int) -> Int{n * n}` keeps its result, and `jet fmt` prints
`-> Int { n * n }`. A second body arrow (`f: fn() -> T -> expr`) or an unbraced
body after the arrow reports **E0080**, whose fix is to write the result type
after the arrow and the body in braces; `jet fmt` leaves it alone, since only
the author knows which part is the result type.

A value body written as fields builds the record, the unnamed struct, which
then builds the struct the result names. That holds after a signature with a
result, a lambda head, an arm's arrow and a value-giving marker block such as
`#run`: a `,` between `name: value` or bare-name members at the body's own
level makes it a record. After a declared result that carries a value, one
`name: value` line is a record too, unless its value starts with `loop`, which
stays a labeled loop. `{x}` and `{}` stay blocks, a lambda with no declared
result keeps one field as a binding (**L0101** shows the `{ {name: value} }`
fix), and a record body where no value is taken is thrown away (**L0508**). `jet fmt` drops a record's inner braces,
`{ {width: w, height: h} }` to `{ width: w, height: h }`, wherever the bare
body reads as the same record; one field with no declared value result, one
pun, `{}` and a record with a comment beside it keep them.

```jet
Rect: struct { width: Int, height: Int }
Box: struct { value: Int }

rect: fn(w: Int, h: Int) -> Rect { width: w, height: h }
wrap: fn(v: Int) -> Box { value: v }
squares: fn(xs: [Int]) -> [{n: Int, sq: Int}] { xs.map(fn(x) { n: x, sq: x * x }) }
```

Function values use a function type with parameter types and a result:
`fn(T1, T2) -> R`. A result may be omitted for a unit callback. A pure
function-value effect bound is written `fn(T1, T2) -[]> R`; other effect sets
replace the empty set. Unmarked parameters have plain read access. A named
function becomes a value only when every parameter can be called with that read
access; parameters requiring `^` or `^^` keep the function direct-call-only
(**E0227**).

A qualified enum payload case written without a call is that case's
constructor as an ordinary capture-free function value:
`Message.Pair` with move-equivalent payloads is `fn(*, left: Int, right: Int)
-[]> Message`; a named payload keeps its labels label-only and fills the slots
such a declared function fills. A payload that is not move-equivalent is taken,
since a copy is never made on its own: `Message.Text` is `fn(^^String) -[]>
Message`, so its constructor value fits only a function type that marks the
take (`fn(^^String) -> Message`, `fn(^^FileWriter) -> Sink`); anywhere else it
reports **E0227**, and over lent elements the copy is written in a lambda:
`names.map(fn(n) { Message.Text(n.copy()) })`. The enum's type arguments are
written on the case (`Holder<Int>.Full`) or come from the result of the expected
function type. In a slot whose function fails
(`request: fn(^^Reply<R>) -> M E!`), the constructor
takes that failing form, as the lambda written there would, with a body that
never fails: `counter.ask(Count.Total)`. A
unit case stays a value (`Message.Quit` is a `Message`), a leading-dot case
never becomes a constructor from an expected function type, and a payload case
whose expected type is not a function keeps the literal's missing-payload
diagnostics.

The same structural callable-value comparison applies inside collection and
aggregate slots: a named function's declaration call metadata does not make
`[String:fn(String) -> String]` a different value type. Required public labels,
parameter zones, effects, and returned-view provenance remain directional
obligations at every container depth; storage never erases those requirements.

Whether a function type's functions can fail is part of its value type wherever
it appears inside another type. A single function value converts between its
failing and non-failing forms where it is passed, stored or returned: a
function-typed parameter `f: fn(Int) -> Int Err!` takes a function that can
fail, and a named function of either form fills it. A converted value passes
each argument on the same way, so a non-failing function argument widens into
the failing form the value's parameter takes. Nothing narrows a failing
argument for a parameter that cannot fail: `f: fn(Int) -> Int` writes no
contract, so only a function that can't fail fills it. Failing and non-failing
functions share one box, which records the form it was made with, and a call
through a failing function type reads that form, so the functions a value
already holds widen with no copy of the value: `[fn(Int) -> Int]` fills
`[fn(Int) -> Int Err!]`, `[String: fn() -> Int]` fills
`[String: fn() -> Int Err!]`, and `[fn() -> Int]` fills `[fn() -> T Err!]`.
The same holds for an optional's payload, a tuple field and a function type's
return. The other direction never holds: `[fn(Int) -> Int Err!]` does not fill
`[fn(Int) -> Int]`, since its callers expect no failure. A function type's
parameter turns the direction around, so `[fn(fn() -> Int) -> Int]` doesn't
fill `[fn(fn() -> Int Err!) -> Int]`, whose callers pass functions that can
fail to functions that expect none. A place both sides may write
keeps one form: a `Shared` cell, a map's key, a type argument, and a written
place, which the callee reads and may replace. A place lent to
`f: ^fn() -> Int Err!` must hold a function that can fail, a place lent to
`f: ^fn() -> Int` one that can't, a list lent to `^[fn() -> Int Err!]` must
hold failing functions, and a function value fills `fn(^fn() -> Int)` only if
its own written parameter promises the same. A function value whose read
parameter promises no failure (`fn(f: fn() -> Int)`) doesn't fill a slot that
passes functions that can fail (`fn(fn() -> Int Err!)`). Each mismatch is
**E0638**.

Every call uses plain parentheses: named functions, methods, fields, indexes,
lambdas and function-valued expressions alike, so `make_adder(1)(2)` calls the
function `make_adder(1)` returns. Calling a function value through `.call(…)`
is **E0802**, and its safe fix removes `.call`. The one place `.call(…)`
remains is a function-typed field that shares its name with a method of the
same type: `value.step(…)` selects the method and `value.step.call(…)` the
field.

```jet
apply: fn(f: fn(Int) -> Int, n: Int) -> Int {
    f(n)
}

make_adder: fn(base: Int) -> fn(Int) -[]> Int {
    fn(n) { base + n }
}
```

### Captures and escaping lambdas

A lambda captures a name for shared read access when the body only reads it.
Writing a captured name requires a changeable binding; otherwise the compiler
reports **E0111**. A lambda that changes an outer name lists it as a `^name`
entry at the front of its parameters: `fn(^hits) { hits += 1 }`, or
`add: fn(^hits, n: Int) { hits += n }` for a named local function. The header
lists exactly the outer names the body changes, by assignment or a `^self`
method call, each once; a missing, unused, duplicate or unknown entry, or one
a parameter of the lambda hides, is **E0232**, and its safe fix adds or
removes the entry. A lambda borrows each name it changes for write, so the
write lands on the owner: `^count: 0; bump: fn(^count, n: Int) { count += n };
bump(2)` leaves `count` at 2. A lambda bound to a local that is only ever
called directly in that scope (a call inside a larger expression, such as
`f() + 1` or a field value, is still a direct call), or handed by its bare
name to a call (`w: fn(^hits) { hits += 1 }; twice(w)`), borrows for each call
it runs in, and one written as a call's argument borrows for that whole call; a
local named function's call lends it as a declared function's does. It reads its
own copy of each
name it only reads, made when the lambda is made, so a call after that name
changed is **E0204** (`^v: [1]; f: fn() -> Int { v.len() }; v.push(2); f()`):
make the lambda after the change, or pass the value as a parameter. An
escaping lambda—one stored in a binding that is passed, stored, or returned,
returned itself, stored in a struct field, or passed to a `^^T`
parameter—must own its captures.
Copy values are copied at closure creation; other clonable values are cloned;
an owned non-clonable value moves. A borrowed non-clonable parameter cannot
escape (**E0120**), and a lambda a function returns cannot write that
function's write parameter (**E0120**): the caller lent it only until the call
returns. A lambda that runs inside the call may write it in place, as the
caller's storage. Stored and returned lambdas cannot change captures: a
lambda that changes a captured local or a captured write parameter can't
escape (**E0233**): it holds that name only for the borrow it is made in, so
state a stored or returned lambda changes lives in a `Shared<T>` the lambda
holds a handle to. A lambda that changes a captured name, stored in a struct
field, a list or an `Option`, or captured by a task body, is refused even when
only a callee runs it. Lent to a call, written there or handed by its name,
it escapes too when the callee keeps that parameter past the call: returns it
(a generic `id: fn<T>(x: T) -> T { x }` included), wraps or stores it
(`Val(f)`), lets an escaping lambda capture it, or passes it on to a
parameter its own callee keeps. A local with no copy (a `Close`
value or another resource) moves into an escaping lambda instead, which then
changes the only value there is. Group children hold loans until join, and
overlapping writers are refused: passing a lambda that changes an outer name
to a callee whose `#Task(.Group)` children or task combinator branches run it
is **E0234**, since those calls could run at the same time as each other or
as the caller; the call also lends what the lambda changes, so another
argument of the same call can't reach it. A task
takes a `#!Copy fn` or `#Once fn` function value it captures, which has no copy to
give, so a later use is **E0121**; it copies a plain function value as it
copies any other copyable capture.
Self-recursion through the lambda's own binding is **E0804**; calling a
non-function is **E0803**.
[`ClosureCaptureModes`](../../Examples/Basics/Functions/ClosureCaptureModes.jet)
shows each capture mode with its output.

Copying a function value copies its captures, each under its own copy law. After `alias: counter.copy()`, `alias` has its own
copy of each captured List and Map. A captured `Shared` still names the same
owner, with one
more strong reference. Whether a function value copies is a fact of its type,
not of a runtime tag. A plain function type (`fn(Int) -> Int`) promises the
copy, so a lambda that captures a value with no copy (an open file or another
resource) has type `#!Copy fn(Int) -> Int`. It can be called again and moved,
but copying it is refused while compiling (**E0211**), even when it captures
nothing. A `#Once fn` value is never copied either, and writing both `#!Copy`
and `#Once` on the same function type is refused as redundant. A conversion may
only weaken these capabilities (`fn` to `#!Copy fn`, `#!Copy fn` to `#Once fn`),
never give back repeated calls or copying. A copy is not a crossing proof: a copied
callback that a task receives still passes the crossing and cycle checks for
every `Shared`, `Cell` and nested callback it holds.

A lambda whose body moves a captured owner (`name.move()`, or an argument to
a `^^T` parameter) gives that owner away when it runs, so it may run only
once. A `task` body, a lambda called where it is written, a `Shared` or
`Cell` field read or update outside a
transaction, and a lambda bound to a local that only direct calls reach run
once per evaluation, and a second direct call of that binding is **E0121**.
Any other such lambda—passed to a call, stored, or returned—may be called
again, so the move is **E0121** at the move: pass a copy (`name.copy()`), or
take the value as a parameter of the lambda instead of capturing it. An
unmarked move there of a name whose copy does more than its move is **E0209**,
whose Safe edit writes `name.copy()`: such a copy is never made on its own, in
a lambda or a loop body.

Function values expose only read parameters when coerced from a named
function. This rule prevents the value conversion from erasing a write or
move requirement. The same capture and call checks apply to interpretation
and generated programs.

### Collection adapters

Concrete lists provide eager `map`, `filter`, `each`, `find`, `any`, `all`,
`sort_by`, and `reduce`; maps provide `each` with key and value parameters.
Call `.lazy()` to enter the deferred `Iter` vocabulary. The lazy adapter set
includes `take`, `skip`, `step_by`, `dedup`, `chunks`, `windows`,
`take_while`, `skip_while`, `flat_map`, `scan`, `fold`, `position`, `min_by`,
`max_by`, `group_by`, and `partition`. `indexed()` yields `{idx: Int, item: T}`.

The zip family is variadic and named. Strict `zip` requires equal lengths and
reports **E0128**; `zip_short` stops at the shortest input; `zip_pad` reaches
the longest input and uses `None`, one typed `fill:`, or typed per-column
`fills:` values. Free calls preserve labels; method calls use `a`, `b`, `c`,
and so on. Zero free inputs produce an empty `Iter<Unit>`; one input is the
identity. `partition(f)` returns `{false_: [T], true_: [T]}`. These adapters
are lazy on `Iter`, while concrete list, map, and set `map` and `filter` are
eager.

Collection result builders cross a native kernel as host callbacks while
retaining the checked Jet parameter conventions. A split builder receives
owned halves; map conflict builders borrow the key and receive owned values.
Static and receiver routes use the same adapter.

`first()` is the consuming positional terminal. Use `skip(n).first()` for a
zero-based selection; an out-of-range selection returns `None`. There is no
`nth` adapter. `min_by` and `max_by` retain the last source item when keys
compare equal. The examples are `Examples/Basics/Functions/Closures.jet`,
`Examples/Basics/Functions/Callbacks.jet`, and
`Examples/Collections/Iterators/IterAdapters.jet`.

The lambda diagnostics are covered by `Tests/UI/lambda_*.jet` and
`Tests/UI/not_a_function.jet`; integration coverage is in `Tests/Cases/Closures/`.

## Errors as values

### Failure contracts and propagation

A fallible value has one shared result carrier. Add `?` after the success type
when success may be absent, and add `!` after a named error domain. A function
signature writes the errors it may fail with after its result; one that
writes none can't fail. The supported forms are:

- `T` — a non-optional success that can't fail; on a signature it is `T Never!`;
- `T? E!` — an optional success with error `E`;
- `T E!` — a non-optional success with error `E`;
- `E!` — unit success with error `E`.
- `T (E1 | E2)!` — an explicit error union; mark the success type optional for
  `T? (E1 | E2)!`.
- `T Err!` — a non-optional success whose errors are not named; unit
  `fn(…) Err!` is the unit form.

A function that writes no failure contract, such as `parse: fn(text: String)
-> Int` or `log: fn(line: String)`, permits no errors, exactly as
`-> Int Never!` and a unit `Never!` do; `jet fmt` writes those without the
`Never!`, and the same holds for a method and a function type, so
`fn(Int) -> Int` is `fn(Int) -> Int Never!`. `Never!` stays where it is not
the default: a top-level `run` keeps it, since the entry's `run` that writes
none has `Err!`, and so does a lambda, whose errors are inferred when
it writes none. A failure passing up out of a function that writes no
contract is E2429, reported once per function at its first failure; its edit
writes `Err!`. On a function with a Jet body other than a top-level `run`,
`Err!` asks for the failures the body lets escape to be inferred: the
function fails with the typed set its body propagates, and an exhaustive
match on the failure sees the precise set.
The set passes as `Err` wherever `Err` is expected: a `!` into an `Err`
contract, and a failure value (a handler's `err`, an `.Err(e)` binding) given
as an `Err` argument, bound or returned as `Err`, compared with an `Err`, or
read for a field only `Err` has (`err.message`). Each member converts through
its declared `impl Err.From(…)` or the Prelude's; a member with neither is
E2402 at that read. A body whose inferred set is empty returns no errors. A
function value keeps its set: like a function that names
its errors, it is not a `fn(…) Err!` value. A trait method slot, an `#Import` or
`#FFI` declaration and a function type have no body, so there `Err!` passes
any error. The contract is spelled the same after every arrow: `-> T Err!`,
`-[IO]> T Err!`, and for a unit function `fn(…) Err!` or `-[IO]> Err!`. A lone
`!` with no error domain before it, after the parameters or after an effect
row's `>`, and a `!` written against the result type are not Jet syntax; E0003
refuses them with an edit that writes `Err!`.

Only the program entry and test bodies may fail without writing a contract:
the entry module's `run: fn()` that writes none has `Err!`, the contract
`run: fn() Err!` writes, so it may propagate a standard-library failure without
a return annotation, and a `#Test` body has the `Result<(), Err>` carrier. On
a top-level `run` that `Err!` is `Err` itself, not an inferred set: each
failure converts into `Err` at the `!` that passes it into `run`, so an
unhandled failure's report names its conversion (`conversion: FindError ->
Err`). A
library function named `run` and the helpers of a test file follow the
ordinary rule. Pin an entry to an application error
with `run: fn() StoreError! { ... }` when that distinction is part of the
interface.

Construct the two sides with `Ok(value)` and `Err(error)`. These are contextual
calls: a user declaration named `Ok` or `Err` takes precedence. `Ok()` is
the unit success value when the expected result has unit success, and its only
spelling: there `Ok` and `.Ok` take no argument (E0104). Leading-dot
`.Ok(value)` and `.Err(error)` values use the expected result type; in pattern
tests, they match the corresponding side, for example `result == .Ok(n)`. A value of an
optional-success type such as `User? DBError!` has exactly three states, and
its patterns name them directly: `.Val(user)`, `.None`, and `.Err(e)`. An
else-less table over it must cover all three (E0307 names the missing state).
A table with an `.Err` arm
handles the failure itself; without one, the failure passes up and the
`.Val`/`.None` arms test the optional.

A failure conversion is one declared rail, a `From` impl whose target is a
failure domain:

```jet
impl StoreError.From(DiskError) {
    from: fn(error: DiskError) -> StoreError {
        StoreError.IO
    }
}
```

The conversion applies when a fallible call propagates: a `DiskError` failure
reaching a `StoreError` contract becomes `StoreError.from(error)`. The target
is `Err`, a Core error, an imported type or a local type marked `#Error`, and
`from` itself can't fail. A conversion into the default `Err` may name a
foreign source type. A typed target must obey the orphan rule: the declaration
must be owned by the source or target side. The compiler reports an undeclared
conversion as E2402, a duplicate as E2405, and a violation of the typed-target
rule as E2406. A `From` impl into a value type such as `Float` is a value
conversion (`Float.from(reading)`), never a failure route.

A failure needs no declared conversion to reach the default `Err` when its
type has text to give: a Core error family member, a showable type the
program marks `#Error` (the type minted from the `Err(.Case(…))` cases of a
function that writes `Err!` is one), or a union of those and `Err`. The failure's
text becomes the `Err` message, and an unhandled report names the conversion
(`conversion: FindError -> Err`); a union's own `Err` member passes through
whole, code and cause kept. A declared conversion wins over this route. A
`#Error` type that can't be shown, such as one holding a function, still
needs a declared conversion (E2402). A catch-all `.Err(e)` arm over a union
that holds `Err` binds `e` the same way, as an `Err`; over a union without
`Err`, `e` is the union. An arm `.Err(.T(…))` for a type `T` that is not
a member of the union can never match, since nothing that fails with `T`
reaches the value any more. It is the warning L0304, which `jet check` reports
and which fails `jet check` or `jet build` only under `--deny-warnings`; the
table is checked without it, and its Safe edit (`jet fix`) deletes the arm. A
name that is no type stays E0305.

A conversion from a generic error type names the type bare, as an impl of a
generic type does (`impl Err.From(Unsent)`), and applies to every instantiation:
an `Unsent<Int>` and an `Unsent<String>` failure both convert through it. It is
declared in the file that declares the type.

A typed failure that converts into the default `Err` stays on it:
`err.as<T>()` gives it back as a `T?`, `Val` holding a copy of the failure
when the one that first converted into this `Err` was a `T`, and `None` when
it was another type, when the `Err` was written directly (`Err("text")`), or
when the `Err` is a compile-time constant. Copies of an `Err` share the kept
value, and each `Err` of a cause chain keeps its own:
`if err.cause == .Val(inner) { inner.as<T>() }`.

A failure whose error type is a member of the enclosing error union widens
into that union without a declared conversion. So does a failure whose error
type is itself a union, when every one of its members is a member of the
enclosing union: each member keeps its own variant in the wider union. Union
membership takes precedence over any declared `impl Err.From(Source)` or
default conversion: a member failure widens as itself first, and conversions
apply only to failures outside the enclosing union (see
[`Examples/Errors/FromSubtypeOverlap.jet`](../../Examples/Errors/FromSubtypeOverlap.jet)). A
failure with any member outside the enclosing union needs a conversion.

A fallible call propagates its failure to the caller: success continues with
its payload and failure returns from the current fallible context. Every
expression that can pass a typed `E!` failure up writes `!` (or `!(text)` to
add one failure-context frame): `call()!`, `call()!(text)`, `call()!.member`,
`call()!.method()`, `loop! x in source` when `Iterator.next` can fail, and
`{x:Sel(args)!}` when a format selector can fail. A format selector is a call:
one that can fail takes a call's suffix after its arguments, `{x:Hex(4)!}`,
`{x:Hex(4)!("gauge")}` or `{x:Hex(4) !! "----"}` (a value fallback only), and
one that cannot fail takes none. `loop?` and a selector's `?` are parse errors
that name the `!` spelling; a `!` touching `loop` is the loop's mark, and a
loop with no source (`loop {`, `loop i < n {`) takes none. A missing value
never leaves a function by itself: it stays an ordinary `T?` value until the
code handles it with `?.`, `??`, `opt?` on an optional call, name, field or
element in a function that returns `T?` (which returns `None` early), or a
`.Val`/`.None` pattern, and reading a field of it directly is
E0310. When a call yields an optional value and can also fail (`T? E!`),
`call()!?.member` passes the failure up and then chains the optional, and
calling a returned function value wraps `(callee()!)(args)`. `call() !! fallback`
on a `T? E!` recovers the failure only: the result is the `T?` itself, so an
absent success stays `None` for a later `??`, `?.` or pattern (`(find(id) !! None)
?? guest`). Where a plain `T` is expected, such a recovery is E0405, which names
the `??` the absent case still needs. A `T? Never!` cannot fail, so its `!!`
works on the `T?` it holds, as `??` does.

The two rails never share a mark. `!` and `!!` belong to a fallible `T E!`
value; `?`, `??` and `?.` belong to an optional `T?` value. `?` or `??` on a
fallible value, or `?.` chained straight off a fallible call, is E0403 with a
Safe edit that writes `!`, `!!` or `!.`; `!` or `!!` on a plain optional value
is E0403 pointing to `?` or `??`. A `T? Never!` value cannot fail and is
handled as the optional it holds.

An unmarked expression that can pass a failure up is E0434 with a Safe edit
that writes the mark; a bare `!` on a call, loop header, or format selector
that cannot fail is L0537 with a Safe edit that removes it. A call whose
failure is handled locally with `!!` or a `.Ok`/`.Err` pattern does not
propagate and takes no `!`. `jet fmt` writes missing `!` marks and removes
stale ones as part of normal formatting.

A call through a generic bound (`value.hex(2)`, or `{value:Hex(2)!}`, on a
`T: HexFormat`) fails as the bound's trait method declares, since any impl may
stand behind it. It takes its mark like a direct call, E0434 when it is left
off, and a caller whose contract has no route from the trait's failure domain
refuses the call (E2404) instead of passing the failure up unmarked.

A `!!` recovery is a branch, like an `if` arm. Where its value is used
(`n: write() !! { … }`), the route gives the call's success type or leaves
(`return`, `panic`, `break`, `skip`): a block that ends in a statement giving
no value is E0116, and one with no last value is E0114. Written as a statement
line of its own, the recovery's value is not needed, so its route may end any
way an `if` arm may: `save() !! {}`, `write() !! { failures += 1 }` and
`write() !! { log(err.message) }` all go on after the line. A statement
recovery that goes on without reading `err` drops the failure without a word:
L0539 `failure_dropped` reports it when the lint policy turns it on (it is
allowed by default), with a Safe edit that discards it on purpose with
`_: err`.

A `T Never!` call supplies `T` in an ordinary value position, including a
source field default evaluated by a generated codec. The codec checks the
default's payload type, not `Result<T, Never>`; an explicit result slot still
retains the carrier. A value arm's expected return type does not apply to
a loop source or an indexed assignment's owner and key.

`??` is the fallback operator for an optional value and `!!` the recovery
operator for a fallible value. Each yields the present or success payload or
evaluates its right side; `!!`'s right side sees the failure as `err`. Their
precedence is looser than `&&` and `||`, and the right side may be a value,
`return`, `return expr`, `skip`, `break`, or `panic(...)`. The right side must
produce the enclosing success type, otherwise the compiler reports E0405.

A chain of fallbacks groups from the right: `a ?? b ?? c` means
`a ?? (b ?? c)`. Each fallback is tried in turn and the last one ends the
chain; parentheses override the grouping, and the formatter writes chains
without them.

`panic(message)`, failed `assert`/`assert_eq`, `#Todo`, a raw Prelude panic, and
scheduler, stream, or foreign-boundary stops enter the shared runtime report
boundary. Program-side runtime breaches use E3001 and the process-stop boundary
uses exit code 70; an explicitly requested process exit keeps its requested
code. An unhandled error returned by the entry function is rendered as a full
report and exits 1. E3002 records the trail of `!(text)` frames, while E3003
reports an expired wait or I/O deadline. See [diagnostics.md](diagnostics.md)
for the complete report shape and fixes.

`#Todo` reports E3011 with its source file, source line, and the checked Jet
type expected at that expression. Native adapters pass those facts to the
shared stop renderer; backend carrier names are not source type names.

### Errors with two audiences (`Display` and `Debug`)

Every error crosses boundaries with two distinct audiences: external callers
(HTTP clients, CLI users, job status pollers, MCP tool callers) and operators
(logs, telemetry, incident records). Error types separate the two texts using
the two built-in formatting traits `Display` and `Debug`:

- `Display` (`display(self) -> String`, `"{error}"`) returns safe,
  caller-facing text. For an `#Error` type, it must never include causes,
  filesystem paths, stack or guest trap frames, SQL queries, internal host
  addresses, OS error codes, or secret values. Unlike ordinary structs and
  enums, an `#Error` type never satisfies a `Display` trait bound via
  structural auto-derivation — it must write an explicit `impl Display` so
  caller-facing boundaries cannot silently leak internal fields.
- `Debug` (`debug(self) -> String`, `"{error:Debug}"`) returns the full
  operator-facing diagnostic description, including any cause chain. When a
  `#Error` type defines an explicit `impl Debug`, auto-lifting into `Err`
  preserves that curated operator detail.

The default `Err` implements `Display` and `Debug` with safe defaults:
`Err.display()` never echoes `self.message` or `self.cause`; if `self.code`
matches a safe opaque identifier token (`[A-Za-z0-9_-]`, 1 to 64 bytes), it
returns `"Request failed (<code>)."`, otherwise `"An internal error occurred."`.
`Err.debug()` returns `self.message` (prefixed with `[<code>] ` when present)
followed by every nested `self.cause` as `\ncaused by: ...`.

Core error types (`IOError`, `DBError`, `HTTPError`, `NetError`, `AuthError`,
`ServiceError`, `PluginError`, `EncodingError`, `DataError`, `TaskFailure`,
`ParseError`, `SendError`, `RangeError`, `AllocError`, and siblings) implement
`Display` so caller text reports only a safe failure category while `Debug`
retains full diagnostics. Core's external boundaries accept `<E: [Display, Debug]>`
and separate caller and operator audiences:

- **HTTP (`core.http.server`, `core.web`):** `HTTPMux` and `web.App` answer
  failed routes, actions, mounts, error boundaries, uploads, and `respond_error`
  calls with `"{error}"` (`Display`) while recording `HTTPErrorRecord` (carrying
  `"{error:Debug}"`, request ID, method, path, and status) to operator `on_error`
  sinks and `error_records()`.
- **CLI (`core.args`):** `CLIErrorReport.from_error` and `ArgsSpec.report_error`
  / `fail_with_error` write `"{error}"` (`Display`) to stderr for the caller and
  preserve/log `"{error:Debug}"` (`Debug`) for operators.
- **Jobs (`core.jobs`):** `JobError.from_error` and
  `JobQueue.fail_with_error` / `fail_with_error_logged` store `"{error}"`
  (`Display`) on caller-visible `JobQueueReceipt.error_reason` and
  `JobQueueEvent.reason`, and `"{error:Debug}"` (`Debug`) on operator-visible
  `JobQueueRecord.error.detail`.
- **MCP / tool results (`core.service`):** `ToolErrorReport.from_error` renders
  caller JSON (`caller_json()`) strictly from `"{error}"` (`Display`) while
  keeping `"{error:Debug}"` (`Debug`) on `operator_detail` for operator logging.

See `Examples/ErrorsAndEffects/Errors/TwoAudienceErrors.jet`.

A function diverges when no path of its body returns to its caller: every
path ends in `panic`, `#Todo`, a `loop` with no `break`, or a call of a
function that diverges. The compiler decides this once per bundle as a least
fixed point, so a public function that only calls a private helper that
panics diverges too, while functions that only call each other do not. A
public diverging function whose return type does not say `Never` gets the
advisory **L2421**, except in an entry file or a
dedicated test file, which have no outside callers.

### Failures that may clear (`Transient`)

`Transient` (core.prelude) is the trait a failure type implements to say
whether the failure may clear if the same request is made again unchanged:
`transient: fn(self) -[]> Bool`. The answer is true only when the failure
names a condition outside the program that the library knows may clear
without any change to the request, and the failure is not a cancellation, a
resource-limit stop, or an outcome the library knows is ambiguous: an
exchange cut off after its bytes may have reached the peer (a broken or
reset connection), or a case named so. A wait that expired or a connection
that was refused is true. A local closed handle, a free-text case that
groups failures from both sides of that line, and any deterministic failure
are false. The answer says nothing about whether a request is safe to send
twice, or about the time left: a retry reads it, and its own attempt count
and the caller's deadline bound the attempts.

Every member of the Core error family implements it, `BuildError` aside.
The true cases are `IOError.TimedOut`, `NetError.ConnectionRefused`,
`NetError.Timeout`, `NetError.DNS(NetDNSError.Temporary(_))` (`NetError.DNS`
delegates to `NetDNSError.transient()`, where `Temporary` answers true and
`NotFound` and `Failure` answer false), `HTTPError.Timeout`,
`HTTPError.ResourceUnavailable`, `WsError.Timeout` and
`ServiceError.Partitioned` (with core.service's `Refused`, which answers
for its reason). `HTTPResponse.error_for_status()` turns HTTP error status
codes into typed `HTTPError` values: statuses `100..=399` stay `Ok`, `408`
and `504` map to `HTTPError.Timeout` (transient), `429` and other `5xx`
statuses map to `HTTPError.ResourceUnavailable` (transient), other `4xx`
statuses map to `HTTPError.Policy` (non-transient), and out-of-range codes
map to `HTTPError.InvalidStatus` (non-transient). Every other case is false,
among them each case of the parse, codec, archive, crypto, data, compute,
environment, module, plugin, regex, time, UI host and allocation errors, a
full or closed channel, a join's `TaskFailure` and a supervised group's
`GroupFailure`. core.db keeps the engine's cause where its result code names
one: `DBError.Busy`, `DBError.Locked` and `DBError.SnapshotConflict` (a
transaction whose snapshot another connection has written past) carry the
engine's message and answer false, since the transaction, not the statement
that met the condition, is what may run again.

`Err` implements `Transient` through a private metadata bit: when `!` or
`!("note")` (error propagation and lifting into `Err`) converts a typed error
into `Err`, the lift captures `source.transient()` onto that bit (or `false`
when the source type does not implement `Transient`), and attaching context
frames with `!("note")` preserves the captured bit. Manually constructed
`Err(...)` and `Err{…}` values fail closed (`false`) and never walk `.cause`
(an outer `Err` whose `.cause` is transient still answers `false`). Calling
`Err.as_transient()` consumes an `Err` and returns it marked transient while
preserving its message, code, cause and context frames. A program's own
`#Error` type implements `Transient` the same way to be retried; Prelude's
bare `#Retry` wrap marker (exported from `core.retry`) calls a marked value
or block again while its failure answers true ([Wrap
markers](Reference/metaprogramming.md#wrap-markers),
`Examples/ErrorsAndEffects/Errors/TransientRetry.jet`).

### Scope cleanup (`#Defer`)

`#Defer { … }` registers a cleanup block that runs when a scope exits. Two
optional arguments choose when and where:

```jet
#Defer { close(file) }                          // .Always, scope: .Block
#Defer(.Err) { print("rolled back") }           // failure exits only
#Defer(.Ok, scope: .Fn) { log.flush() }         // when the function returns Ok
#Defer(.Ok, scope: .Transact) { notify(user) }  // after the transaction commits
#Defer(scope: outer) { print("pass done") }     // each pass of loop `outer`
```

The first argument is `.Always` (default), `.Ok`, or `.Err`. `scope:` is
`.Block` (default, the enclosing block), `.Fn` (the enclosing function body),
`.Transact` (the innermost enclosing `#Transact` body), or the bare label of
an enclosing loop, whose scope is one pass of that loop. A target that does not
enclose the `#Defer` is E0523. A single-statement `#Defer { close(resource) }`
satisfies the resource's close duty (E0509). The body cannot leave its scope:
`return`, `break`, `next`, and `?` inside it are E0512.

Each scope has exactly one outcome, fixed before its cleanup runs. `.Ok` means
the scope fulfilled its contract:

| Scope | `.Ok` outcome | `.Err` outcome |
|---|---|---|
| block, loop pass, labeled loop pass | left by fallthrough, `return`, `break`, or `next` | left by a propagated failure or a stop |
| function (`.Fn`) | returned normally, with a non-failure value | returned a failure or stopped |
| `#Transact` body (`.Transact`) | committed | rolled back (any exit other than the body's clean end) |

A stop is a panic, trap, cancellation, deadline expiry, `process.exit`, or
`os.stop`. A `.Fn` outcome cannot be known inside a transaction that has not
ended yet; a `#Defer(.Ok, scope: .Fn)` or `#Defer(.Err, scope: .Fn)` written
inside `#Transact` gets the advisory L2513, whose fix names `scope: .Transact`.

At the exit of a scope `S`:

1. The exit route is chosen: fallthrough, `return v` (the value is evaluated
   first), `break` or `next` (the label resolved), a propagated failure, or a
   stop.
2. Inner scopes being left unwind first, innermost out, each running steps 3–5.
3. If `S` is a transaction, it commits (clean end) or restores its snapshots,
   latest first, and drops its buffered `Shared` writes (any other exit). The
   outcome is now fixed.
4. `S`'s cleanup runs in one reverse order by registration position:
   `#Defer` bodies of every kind, value drops and `Close`s, and records handed
   over from inner blocks interleave in that order. For each `#Defer`, `.Always`
   runs, `.Ok` runs only on the Ok outcome, and `.Err` only on the Err outcome.
5. Control transfers to the chosen target, or the stop keeps propagating.
   Cleanup never turns a panic into a recoverable error.

**Names a cleanup reads.** A `#Defer` body is checked as code at its scope's
exit. A name declared in the target scope or outside it is read in place at
that exit, so the cleanup sees its final value and may write it with `^`. A
name declared in a block strictly inside the target scope dies before the
cleanup runs: it moves into a hand-over slot of the target scope when its own
block ends, and stays usable until then. Such a name must be an owned value
that can move (E0524: not a borrowed parameter, view, guard, or a value of an
inner region); the cleanup cannot write it (E0525); and once one cleanup holds
it, only the earliest-registered cleanup over that name may take it, and code
after the `#Defer` may not move it (E0526). A hand-over slot whose value no
cleanup took is closed and dropped when the target scope ends.

**Cost.** A `#Defer` with no loop between it and its target scope runs inline
with no allocation; one registered conditionally keeps one stack flag. Under
loops with known trip counts its records live in a fixed stack array. Under
any other loop each pass allocates one record through the active allocator, so
the site carries `Mem.Alloc` (a `!Mem.Alloc` denial rejects it) and gets the
advisory L2512, whose fix names a per-pass `#Defer` or one `.Fn` cleanup over
an owned list.

**A failing cleanup.** On a normal exit a cleanup that panics becomes the stop,
and the remaining cleanup runs on the stop path. On the stop path each cleanup
runs with the unwinding stop masked (a cancellation or deadline does not reach
it) and under its own 5-second deadline, observed at its wait points like any
`#Context` deadline. A failure inside it (a panic, a trap, its deadline) stops
only that cleanup: the remaining cleanup still runs, and the failure is
reported under the first one after `while cleaning up, this also failed:`.

### Cleanup at a process stop

An explicit stop runs active cleanup before the process ends. `#Defer`
bodies, drops, and `Close`s run in the reverse order described above, and
`os.atexit` handlers run in registration order after
scope cleanup. Work registered after the stop does not run. A host kill or an
abort does not promise these finalizers.
The ordinary process root follows the same rule for a runtime stop: lexical
`Close` and deferred cleanup run before the report is delivered with exit 70.
A non-unwinding native call boundary transports the stop to its caller for
cleanup, without exposing a successful return value.
If the first stop happens in an exit handler, the remaining handlers already
registered before that stop are still owed cleanup, in registration order.
Handlers registered after the stop do not run; their adopted captures are
released inside stopped cleanup. A failure during stopped cleanup follows
[the failing-cleanup law](#scope-cleanup-defer): it stops only that cleanup,
the remaining cleanup still runs, the failure is reported under the first
stop's report after `while cleaning up, this also failed:`, and the process
exits 70.

### Handling and discarding failure values

The compiler rejects an unchecked fallible value (E0401), a fallible call used
as a bare statement (E0402), a discarded `#MustUse` result (E0419), a failure
that does not fit the enclosing domain (E0403), `Ok`/`Err` outside a result
context (E0404), and a bad fallback (E0405). Handle the value, propagate it,
or bind it. The sole intentional-discard spelling is
`.drop("reason")`; the reason is part of the source-level audit trail. An
optional result is absence, not failure, so a statement drops it as it drops
any other value: `items.pop()` and `groups.remove(key)` stand alone, and a
pure call whose `T?` result goes nowhere is L0508 below.

Two other lost values are tidy errors (L0508 `discarded_pure_result`): `jet check` and `jet build` list them and
fail, and `jet run` and `jet dev` neither stop on them nor print them. A
statement that calls a pure function and ignores a non-Unit result does
nothing: the call is pure when its solved effect row is empty, it cannot
fail, and it passes nothing with `^`. Calls with effects or `^` arguments may
still drop their result, and an arrow loop body that is a Unit statement
(`loop n in xs { sum += n }`) loses nothing. The last line of a named function
with no written return type is the other case: the function returns nothing,
so a non-Unit value there is lost, and the fix is the missing `-> T` or
`.drop("reason")`. Lambdas passed where a function type is expected are
unaffected, because their result type comes from that type or the body. A
stored lambda follows the named-function rule. When a
return type is written and the last line does not match it, E0113 reports
the value's type or shape and names the conversion or wrap; the declared
return type is the contract and is never the suggested fix.

An infallible unit call, whose callee writes no return and no contract, also
has no result to lose: its checked `Result<Unit, Never>` carrier is classified
by its `Unit` success value. This does not expose effects intentionally hidden
by an audited `#Unsafe` block or change the callee's public effect row.

## Physical dimensions

The compiler knows the dimension identities of `Length`, `Time`, `Speed`,
`Area`, and `Temperature`. Addition, subtraction, and comparison require equal
dimensions; a mismatch is E0359 before code generation. Multiplication adds
normalized exponents and division subtracts them, so `Length / Time` is
`Speed`, `Length * Length` is `Area`, and `Speed * Time` is `Length`. Semantic
index and API snapshots serialize normalized identity and numeric base; runtime
values carry only the numeric base.

Currency remains nominal. A `#UnitFamily` declaration (`#UnitFamily(Currency) { usd, eur }`
or `#UnitFamily(Length, base: m) { ... }`) is Jet's single unit-family model:
the compiler owns the closed dimension, rational scale/offset, and affine
algebra checker, and generic code abstracts over units through
`Quantity<Dimension, Kind>` bounds with no separate `Unit` trait. A user quantity family declares a base and exact
rational scale/offset with stable package identity. A nonzero offset mints
separate `Point` and `Delta` types for each member. Sema owns closed affine
algebra and exactness: implicit conversion is value-aware and never rounds,
destination-owned exact conversion returns `Result`, and
`_rounded(value, mode, digits: n)` is the explicit fallible rounding path.
Modes are `TowardZero`, `Floor`, `Ceiling`, and `NearestEven`; `digits` is
nonnegative destination decimal places, and the rounded rational must be
exactly representable by the destination. Imported `Quantity<Dimension, Kind>`
retains its concrete unit through checking, API freeze, semantic inspection,
Codable, AOT, and interpreter lowering.

Dimension identities retain raw UTF-8 axis names. Their percent escapes protect
only the separators `%`, `;`, and `:`; decoding does not reinterpret non-ASCII
UTF-8 bytes as separate characters.

## Ownership and borrowing

Jet has one explicit ownership contract. A parameter without an access marker is
always a read parameter; sema decides this from the signature and never raises
it to write or take access from body usage. The public surface is:

| Source type | Access | Call site |
| --- | --- | --- |
| `T` | read; the callee cannot mutate the caller's value | plain |
| `^T` | exclusive write/edit access | `^place` on named arguments; plain on receivers |
| `^^T` | take; ownership moves to the callee | plain on last use, or optional `^^name` on whole names |

Named arguments passed to a `^T` write parameter carry `^` at the call site,
receivers stay plain, and whole names passed to a `^^T` take parameter may
write `^^name`. For
non-scalar values, a read call borrows the existing value without an
allocation. A body write through an unmarked parameter, or passing it to a
write or take position, is a hard error at the definition or call site; add
`^` or `^^` to the contract. An owning destination never copies on its own: a
read value entering one is written `x.copy()` (E0120 otherwise, with the Safe
edit), or the parameter is declared `^^` to take it. A bare `:` binding of a
place remains a read window.

Move facts follow executable control-flow paths. A loop repeats a move only
when that path reaches its back edge (including `skip`); a `return` or `break`
after a move ends that path instead. Assigning a fresh whole value clears the
old move fact before another iteration. A move completed before the loop, or
while evaluating its one-time collection header, is not repeated by the loop
body. An owned pattern table such as
`if owned.move() == { .Object(entries) -> … }` consumes its subject once and binds
each arm's payload from that already-checked subject, not by moving it again.
This includes tables used as value tails: testing the next arm does not
consume the original subject a second time.
Owning `Dyn` and `DBValue` constructors accept explicit payload transfers,
for example `Dyn.Text(text.move())`; the payload stays moved and is not copied.

Public Jet APIs return newly computed answers. Use one
value, tuple, or named struct for multiple results, including trait requirements
and callback contracts. Do not make callers initialize a dummy `^T` merely to
receive an answer. This is an API-review rule, not a syntax prohibition.
Keep `^` for genuine edits, stateful handles, accumulation, reusable capacity,
checked byte readers and fixed storage, streams/writers, and raw foreign
signatures. A buffer's capacity can be an input even when its prior bytes are
not. Private helpers and compiler-generated machine destinations remain internal
choices; source returns do not guarantee copy elision or allocation avoidance.
Those performance claims require exercised proof.

```jet
bump: fn(n: ^Int) { n += 1 }
archive: fn(name: ^^String) -> String { name }

run: fn() {
    ^score: 41
    bump(^score)
    saved: archive("vault")
    print(saved)
}
```

The sigil on a method receiver is written at its definition. Plain `self` is a
read receiver; `^self` is a write receiver; `^^self` consumes the receiver.

```jet
Player: struct {
    hp: Int,
}

impl Player {
    show: fn(self) -> Int { self.hp }
    heal: fn(^self, amount: Int) { self.hp = self.hp + amount }
}

run: fn() {
    ^player: Player{hp: 10}
    player.heal(2)
    print(player.show())
}
```

Writing through a read receiver is E0205 and points to `^self`. Calling a
`^self` method needs a changeable receiver: a `:` binding is E0111 and a read
parameter is E0205, each quoting the method's signature line.
Every call writes `^` before each named argument it changes (`bump(^score)`,
`grow(^st.items)`, `sort_part(^values[0..2])`, including forwarded `^`
parameters and `^<>` on a named pipe head in the first pipe step), with E0228
when a mark is missing or disagrees with the signature; `jet fmt` inserts every
required mark from the checked compile. Method receivers stay plain
(`items.push(3)`, `buf.seal()`) and operators never carry a call mark; a mark
on a receiver, read argument, fresh value, copied type, function item, or field
take is E0225. Using the same name twice while a write access is live is E0204:
pass `x` once, or materialize `x.copy()` first. A write argument writes only
once the call runs, so a later argument may read `x` when that read ends with
its own evaluation (`grow(^xs, xs.len())`, like `xs.push(xs.len())`, or a
copied scalar in `add(^n, n)`); a later argument the call keeps holding, moves,
or writes is still E0204, and so is `x` passed on to a nested call
(`grow(^xs, f(xs))`), whose parameter may keep or take it. A part of a list
passed to a writing parameter is a write window by itself
(`sort_part(^values[0..2])`). A write window bound to a name is made by
`in_place`: `edit: values[2..3].in_place()`.

### Copies, moves, and owned destinations

A named binding passed to a take parameter moves into the call; it needs no
call mark, while an optional written `^^name` on a whole name is accepted and
checked (`jet fmt` leaves optional `^^` as written), and a whole
`name.move()` written straight into a `^^` parameter is E0225 rewriting to
`^^name`. A written `^^name` always ends the name, whatever its type: after
`send(^^p)`, a use of `p` is E0121 until `p` is assigned again. For a value
whose copy is the move's own work (`p: Bool`, `p: Int`; see below) the fix
removes `^^`, passing a copy; for any other type (`p: String`) it writes
`p.copy()` in place of `^^p`. Without the mark the call is the name's last
use unless the name's copy is the move's own work: any
later use on any path, or a later iteration of a loop the name outlives, is
E0209, which names the call and teaches `x.copy()` or a reorder. Jet never
hides a copy that costs more than a move to make that call work. A name in two argument slots of
one call has no last use in that call, so a take slot is E0209 there. A field
of an owned name stays in its owner, so a take parameter or other owning
position (binding, field, element, return) receives either a written copy,
`owner.field.copy()`, or the field itself, `owner.field.move()`, so a partial
move is always visible; an unmarked `owner.field` there is E0209, whose Safe
fix writes `.copy()`, unless its copy is the move's own work (`p.age: Int`).
A `:` binding of `owner.field` views the field and copies nothing. One call
that reads a name through one argument and takes it
through another is E0204. A captured name passed to a take parameter inside a
lambda body moves `x` into the lambda: `x` is gone after the lambda is made,
and a second call of the lambda binding on any path is E0121.
A literal, `x.copy()`, or call result is a temporary and
may enter a take parameter without another marker. A temporary with cleanup
lent to a read parameter (`show(open_log("x"))`) closes exactly once, when its
statement ends; one made in a branch or a loop condition of the statement
closes right after the call that reads it. The result of a call that returns a
view (`-> Directory from self | picked`) is borrowed, not owned: passed on,
bound with `:`, wrapped in a carrier, or taken apart, it closes nothing, and
its owner closes it. A trait method's `from` clause holds through the trait
the same way: a call on a trait value or a bounded type parameter returns a
borrowed view, and its owner can't be moved or changed while the view lives
(E0212). A value with no borrowed form has nothing for a `from` clause to
lend: a Copy value is copied whole, and copying a `String` never copies its
bytes (see String storage). A `from` clause on a parameter or result whose type
is a Copy value or a `String`, alone, optional, or as the success of a failure
result whose error type holds no view, or on such a function type's result, is
E2309, and its edit deletes the clause. An error value that holds a view
(`Err(Bad{v: window})`, `window` a view into `m`) lends it on the failure rail as a success
value would: its owner stays borrowed by the caller's `err`, `.Err(e)`
payload, or propagated failure, and an owner local to the function can't be
lent out (E2305). `x.copy()` is the one copy spelling; it is a compiler-owned method that no type can redefine, and
it creates an independent owned value. `.clone()` is not user-typable Jet
syntax. Copying a value that Jet cannot
duplicate, such as a function or trait value, is E0211. A type declares that
its values move and never copy with `#!Copy`; copying such a value, or a
value that holds one, is E0211 too. Generic code that copies a value of its
type parameter (`.copy()`, a list spread, a struct update) is checked against
each type it is called with: a call whose type argument can't be copied is
E0211 at that call, also when the copy sits in a generic function the callee
passes the type on to.
`Copy` takes only the signed form: a type
copies when its parts do, so a bare `#Copy` adds nothing and is E0903, whose
edit writes the `!`. A `#Linear` type goes further: each value must be
consumed exactly once on every path. One left unused at the end of its scope
is E0140, one consumed on only one branch of an `if` is E0141, one lent or
shared instead of moved is E0142, and `consume` outside `#Unsafe` is E0143
(Examples/ErrorsAndEffects/Effects/Linear.jet). Copying a scalar is
legal but redundant.
The Core-only `IOOperation` carrier is a payload-free runtime `Copy` enum;
its explicit `.copy()` has no allocation and does not make the type a user export.

```jet
name: "vault"
saved: name.copy()
print(name)
print(saved)
```
See [`copy_verb.jet`](../../Examples/Memory/CopyVerb.jet) for the
explicit-copy form.

The compiler chooses when a name is unmarked, and `.move()` and `.copy()` give
exact control. `ys: xs` reads a place
through a view, `^ys: xs.copy()` makes an independent copy, and
`^ys: xs.move()` moves `xs` exactly: `.move()` is accepted in every value
position (binding, assignment, field initializer, collection element, result),
and any later use of `xs` is E0121 naming the move. `.move()` below a collection
element (`items[i].tags.move()`, whose copy is spelled `items[i].tags.copy()`)
is E0225; on a read or write parameter it is E0201. A call argument that takes a
resource-holding field out of a write parameter or window (`next(self.r.move())`)
is E0211, as the unmarked `next(self.r)` is: a stop inside the callee before the
field is refilled would close the resource twice. A read call borrows and
copies nothing. An unmarked name at an owning position (a binding, assignment,
field initializer, collection element, result, conditional arm, capture, or
take argument) moves at its last use. Where a later use, or the next
iteration of a loop the name outlives, still reads it, the position keeps a
copy, and that copy is left unwritten only when it is exactly the work of the
move it replaces: plain data, with no allocation, reference count, cleanup,
resource or ownership restriction anywhere inside (`Bool`, `Float`, `Char`,
the sized integers, a payload-free enum, and structs and tuples of them), at
any size, since a kept copy and the move it replaces copy the same bytes on
every tier. `Int` is kept the same way: an inline `Int` is its bits, and a
heap `Int` is the one counted value, whose reuse counts its shared limbs
instead of copying them (`Int(lo..hi)` likewise, through its base). A
`View<T>` is kept the same way too: its copy windows the same
owner's buffer with no count or cleanup, so it is the work of its move, and
how long it may live stays the view rules' (E2305). Every other retained copy
is written `.copy()`: `String`, collections, optionals and results, and
anything holding one.
An unwritten one is one E0209 at the site that labels each later use, with the
Safe edit writing `name.copy()`; `jet fix` applies it.
A use in `return`, or in a loop's `break` value, is the last use for the loops
it leaves. Values that cannot be copied (resources, one-pass iterators, consume
duties, tasks) keep E0121 on the later use, with no copy edit. Named arguments to `^T` write
parameters carry `^` at the call site while receivers stay plain, and whole
names passed to `^^T` take parameters may write `^^name`, which ends the name.
See [`view_move_copy.jet`](../../Examples/Memory/Views/ViewMoveCopy.jet)
and [`retained_copy.jet`](../../Examples/Memory/RetainedCopy.jet).

After a partial move from an owned local, assigning a replacement to that
field initializes that field and its descendants again; it does not restore a
moved ancestor or an unrelated moved field.

### Named views and places

Raw reference syntax is not a first-class Jet value: `-> ^T` return types,
`^T` fields, and `#Ref` provenance are not in the grammar. A named `View<T>` or
`ViewMut<T>` can cross a return or aggregate boundary only when sema proves a
bounded set of receiver, parameter, or static owner paths for each output slot.
Every possible owner remains live while the view is live. Lists, tuples, options,
results, enum payloads, named aggregates, callbacks, and closed trait dispatch
carry the same hidden relation. Temporary owners, unbounded dynamic dispatch,
and incompatible read/write paths are E2305.
A value `if` or arm table handed back as the result (a `return` or the last
line) has no view of its own. Each arm that reaches the end proves its own
value's owners, including names its pattern binds (`.One(values) -> values`).
An arm that leaves with `return` or `panic` hands back nothing there.
Constructing a struct prefixes each contained view's output path with its field
name, including nested structs and views already bound to local names. This
does not turn a local owner into a caller-owned one: returning such an aggregate
still rejects views into values made here or consumed by a `^^` parameter.
A positional enum constructor preserves the payload's access: with
`edit: values[0..1].in_place()`, `Choice.First(edit)` fills a declared `ViewMut<Int>`
payload with that write window. It cannot grant write access to a read-only
parameter or turn an unmarked owned slice into a write view.
A name bound to one map value (`w: m[key].in_place()`) reads and writes as that value.
Where a `ViewMut<V>` of the value's type is expected (a return, a parameter),
it is a window over that one value, used as `w[0]` like the one-element list
window `xs[i..i].in_place()`. A `slot: fn(m: ^[String: [Int]], key: String) ->
ViewMut<[Int]> from m` whose body binds `w: m[key].in_place()` and returns `w` lets the
caller edit the entry by `s[0].push(1)`. A missing key stops as `m[key]` does,
and while the window lives the map cannot gain or lose entries (E0220, E0212).
Text crosses a boundary as a plain `String` that owns its bytes.

An ordinary owned field owns its value:

```jet
Span: struct {
    text: String,
    meta: String,
}

describe: fn(source: String, kind: String) {
    value: Span{text: source.copy(), meta: kind.copy()}
    print(value.text)
}
```

Use `Shared<T>` or `Slots<T>`/`ID<T>` when many owners need one value. A plain
owned `String` is not a borrowed window. A read-only value, or a value a named
view reads in place, entering an owning slot is never copied on its own: its
copy is written `.copy()` (E0120 otherwise, with the Safe edit). This covers
bindings, returns, fields, collection elements, enum payloads, fallback
values, and stored read-only captures. A `View<T>` itself is no such value: it
fills any owning `View<T>` slot as it is, a read parameter's included, and its
declared boundaries retain their provenance; `ViewMut<T>` is never copied
implicitly.
An imported function's declared `from` contract follows its module-alias call
too: an eager comparator may read that returned window without taking it away
from the caller.
The written copy follows one rule, shared by AOT, interpreter,
comptime, and web lowering; each engine marshals the sema-approved result.

A place is a name followed by its maximal field, index, or range projection. A
bare place is a checked read window; `place.in_place()` is the exclusive write
window; and `place.copy()` creates independent owned storage.

```jet
^values: [10, 20, 30, 40]
read: values[0..1]
edit: values[2..3].in_place()
copy: values[0..1].copy()
```

The windows above are disjoint. A bare read window remains a view in a non-owning
place, and its copy is written `.copy()` where it enters an owning slot. A
read-only `[T]` parameter is such a non-owning place: a `View<T>` name or field,
or a bare range of a place, reaches it as it is, with nothing copied, and a
read-only `View<T>` parameter takes a `[T]` name or field the same way. A take
`[T]` parameter is an owning slot, so a `View<T>` reaching it is E0120 with the
Safe `.copy()` edit. A copy the callee writes of a window it was lent owns its
elements, so it outlives the window's owner. Constant disjoint indexes
and ranges lower through a safe structural split; known fields are disjoint;
dynamic projections conservatively overlap. Jet's sema validates these facts.
A call or temporary is not a place: bind it first (E0213).
Method calls do not extend a place, so `values[0..1].sort()` calls `sort` on
the maximal range, which `sort`'s `^self` makes a write window while keeping the
receiver unmarked.

Sema keeps one provenance and alias graph for every borrowed window, regardless
of whether the runtime representation is a string slice, `View<T>`, arena
window, buffer, or matrix window. An owner is identified by declaration, not by
spelling: a local uses its definition identity, a public function parameter its
zero-based position, and static storage its declaration. Shadowing therefore
creates a different owner. A place is an owner plus ordered field, index, or
range projections; reborrowing preserves that owner.

Pattern payload bindings retain the matched place's owner. A payload borrowed
from a parameter may therefore supply a returned view `from` that parameter;
a payload taken from a local or consumed parameter cannot outlive its owner.
A nested write-pattern binding reborrows its parent's write access. While the
child is live, overlapping accesses through the parent are suspended; accesses
through the child do not create an independent competing loan.

Each view fact records place, read/write access, lexical extent, source kind, and
invalidation state. Read views may overlap. A write view is unique and cannot
overlap any live read or write view. Different known fields are disjoint; ranges
and indexes overlap unless sema proves otherwise. Moving or replacing an owner,
writing an overlapping place, or resizing or relocating its storage is E0212
while a view is live; a call of a lambda that writes a captured owner writes
that owner. Arena reset or close invalidates its views; a later read is
E0632. Facts end after the last use or at lexical scope, whichever comes first;
control-flow joins and loops keep invalidation conservatively. Captures and field
projections preserve the fact. A captured or returned view crossing a task or
channel boundary is rejected once as E1102.
Access through a stored field such as `parts.left[0]` uses that field's view
fact, not another window stored in `parts.right`. Only its own loan and its
reborrow ancestors are exempt; a live descendant still suspends overlapping
accesses through the parent field.

View provenance carries a view fact through public calls, returns, aggregate
fields and elements, generic instantiations, methods, function values, lambdas,
and trait dispatch. Each output slot has a bounded deterministic source set;
branches and compatible trait implementations union their sources. All paths
for one output slot must agree on access. Open dynamic dispatch without a
proven contract, temporary owners, captured mutable views, and incompatible
access paths are E2305. Function types carry the same hidden relation;
a generic callback without a narrower declaration conservatively keeps every
compatible non-scalar argument live.

Public API snapshots publish each relation canonically, as a
`; views = slot=relation|…` suffix of the function's row (`$` is the whole
result). One source is `source;access:...;path:...`; a union is
`one_of(source;path:...,source;path:...);access:...`, sorted by stable source
identity. Adding, removing, or changing a possible source changes the API digest
and is a breaking provenance change. The IR builder receives only sema-approved provenance
and lowering flags; it does not infer owners, overlaps, lifetimes, or escapes.

One object is shared through `Shared<T>` and linked back to through
`Shared.Weak<T>`, whose fields read and write directly
(`bob.parent?.hp -= 1`); a function that reads one place takes that place as a
read parameter.

A method's field footprint is the set of receiver
fields its body reads or changes through `self`, including the footprints of
sibling methods it calls on `self`; any other use of the whole `self` makes it
the whole record. A receiver may state it, `^self.log` or `^self.[log, hits]`;
the stated set must name stored fields and cover the body (E0231). Public
methods publish the footprint (stated, else inferred) in the API snapshot as
`; footprint = self.[a, b]`. A call touches only its method's footprint, not
the whole receiver: a view into one field stays live across a call whose
footprint leaves that field alone (`head: world.bodies[0..<2]` then
`world.log_hit(7)`), while a call whose footprint reaches the viewed field, or
a method that uses the whole `self`, is E0212 while the view is still used.
A write loop over one field locks only that field in the same way. The body of
`loop ^body in world.bodies` may change another field (`world.hits += body`)
and call methods whose footprint leaves `bodies` out. Using `world.bodies`, the
whole `world`, or a method whose footprint reaches `bodies` there is E0507.

### Block footprints

Without introducing new syntax, Jet infers what any checked block or line range
reads, writes, takes, and performs as capability effects directly from the
checked function body, solved receiver field footprints, and checked effect
facts (canonical `JetSema` analyzer projected through `JetSemIndex`). Accesses
merge under the lattice `read < write < take`:

- Direct field reads and writes report dotted field paths (`state.limit`,
  `state.hits`); calling a method with a bounded receiver footprint
  (`^self.[hits]`) expands onto those fields rather than the whole record.
- Bindings declared inside the selected block or range are excluded as internal
  locals; explicit copies and compiler-materialized copies stay `read`, while
  moves, `drop`, and `close` report `take`.
- Effects (`IO`, `FS`, `Net`, `Unsafe`, etc.) are scoped to the
  selected statements from direct effect spans and transitive solved callee
  effects, so pure blocks inside an impure function report no effects.
- `jet inspect footprint FILE:LINE[-LINE] [--json]` prints the inferred reads,
  writes, takes, effects, and aggregated root parameter signatures
  for any checked line or range, failing closed on non-checking files.
- JetLSP displays the exact same inferred footprint in hover (on compound block
  headers and selected ranges) and in code lenses on compound blocks, and offers
  the `Extract function` (`refactor.extract`) code action whose generated
  parameters carry that exact inferred footprint (`x: T`, `x: ^T`, `x: ^^T`).
  See `Examples/Tooling/BlockFootprint/BlockFootprint.jet`.

### String storage

A `String` is one 24-byte value (three machine words) on every tier and at
compile time. It has three forms, none visible in the language:

- up to 23 bytes are held in the value itself;
- a literal names its bytes in the program image;
- a longer text is a range (start, length) of a buffer that one String owns.

A String has one owner: no two Strings ever own one buffer, so a write to a
String never checks for or copies around another holder. Copying a String
(`.copy()`, the one copy spelling) copies its bytes, and every copy
keeps its own text whatever another copy does next. A slice (`trim`,
`trim_start`, `trim_end`, `before`, `after`, `byte_slice`, `slice`, a line of
`lines()` or a piece of `split`) is a plain `String`: one that stays in its
function as a view (see Zero-copy string views) reads its source's bytes and
copies nothing; any other is its own copy, held in the value when it is short.
So no String keeps alive bytes it does not hold. A sole owner cut down in
place (`truncate`, `remove`, `s = ""`) gives back room beyond four times what
it holds, unless it asked for that room (`String.with_capacity`, `reserve`).
`s += t` writes into the room after `s`'s text, and `s = "{t}{s}"` writes into
room before it the same way. A text that must move gets room for its length
again at the end it grows, so a growing history copies its bytes O(log n)
times. See [`StringLayout.jet`](../../Examples/Text/StringLayout.jet)
and [`StringStorage.jet`](../../Examples/Memory/StringStorage.jet).

A String's bytes are always valid UTF-8: `String.from_bytes` fails with a
`UTF8Error` on bytes that are not, and `String.from_bytes_lossy` writes
U+FFFD for each broken sequence. `len()`, `slice(a, b)` and `chars()` count
Unicode scalars, and `count_bytes()` counts bytes; none of them counts
graphemes. `trim`, `before`, `after`, `split` and `lines()` cut only between
scalars. `byte_slice(a..<b)` cuts at byte offsets, and a scalar the cut
splits at either end becomes one U+FFFD: `"hé".byte_slice(0..<2)` is `h`
followed by U+FFFD. These rules hold for every form above and on every tier.

A changeable String, or a `^String` parameter, is the one owner of its text
and builds it in place. `String.with_capacity(n)` starts empty with room for
`n` bytes; `s.push_str(text)` appends text as `s += text` does;
`s.push_byte(b)` appends one `U8`, an ASCII byte (below 128) as itself and any
other byte as U+FFFD, so the text stays valid UTF-8; and `s.clear()` empties
the text as `s = ""` does, so a sole owner keeps the room it asked for.
`insert`, `remove`, `truncate` and `reserve` edit the same place, and a `:`
String refuses every one of them. The edits run through one runtime path on
every tier, on the web and at compile time. See
[`StringBuilder.jet`](../../Examples/Text/StringBuilder.jet).

Copies of one String may live in different tasks. Each copy owns its own
bytes, so handing a String to another task copies them once and needs no
atomic count or claim: no task ever writes or frees bytes another task reads.
See
[`StringCopiesGrowAcrossTasks.jet`](../../Tests/Run/Concurrency/StringCopiesGrowAcrossTasks.jet).

### Zero-copy string views

Binding `String.trim()`, `.after(sep)`, or `.before(sep)` to a local creates a
zero-copy view into the receiver's buffer when sema proves the binding cannot
outlive its owner. The Jet-level type remains `String`.

```jet
^padded: "  user@jet-lang.dev  "
email: padded.trim()
domain: email.after("@")
print("padded still readable: {padded}")
```

A local view may chain another string-view operation, be interpolated, or be
copied with `.copy()`. An owning destination never copies a view on its own:
the view's copy is written `name.copy()` (E0120 otherwise, see String
storage). A slice call handed back on a parameter or the receiver hands back
an owned `String` and does not move the original owner. A slice of a local the
function owns (a view binding, or `trim`, `after`, `before`, `slice` or
`byte_slice` called on that local) would outlive that owner, which is freed when
the function returns, so handing it back (a `return`, a value tail, an arm
handed back whole, or a field of a struct handed back) is refused with E2305
(a bare view binding handed back is the E0120 above): hand back
`name.copy()`, or take the source as a parameter. Storing such a slice
where it outlives its owner (a local, field, or element declared outside the
owner's block, a parameter or the receiver, or a list `push`/`insert` into one)
is refused with E2305 too. Text crosses a function boundary only as the
caller's own `String`, so a `from` clause has nothing to lend there (E2309). See
[`string_view.jet`](../../Examples/Memory/Views/StringView.jet) and
[`returned_views.jet`](../../Examples/Memory/Views/ReturnedViews.jet).

### Shared state, local cells, and pools

`Shared<T>` is a lock-guarded, copyable handle. `Shared{value}` constructs it and
infers `T` from the value; `Shared<T>{value}` names `T`, and the value adapts to
it like any typed literal's field. `shared` is an ordinary name,
not a construction word. A field read takes one read lock and a field write one
write lock; a read-modify-write such as `config.hits += 1` holds one lock across
both halves. Each statement is one atomic step. Cloning a `Shared<T>` clones the
cheap handle, not the payload, so it can cross a task boundary without `^^`.
`shared.capture()` (or `shared.capture(projection)`) takes a snapshot: its own
copy of the value (or of the projection's result), read by `snapshot.value()`,
and the revision it was read at, against which `shared.try_replace(snapshot,
value)` publishes. A snapshot names its cell through a weak handle, so it is
not a strong owner: it leaves `strong_count()` as it was and keeps no value
alive.
A type may declare strong `Shared` edges back to itself (a linked list, a tree);
the cycle check runs at the write. A write into a shared cell, its edit guard's
`.value`, or `try_replace`, whose place can hold a strong edge back to the cell's
type, is rejected with E0221 unless the stored value is built in place: a
literal, a new cell (`Shared{T{…}}`) whose fields are built the same way, a value
whose type has no strong path back, or a `:` name bound to a new cell in the
same run of its scope and read nowhere else since. A writing call
(`cell.kids.push(kid)`) is checked the same way for each argument. Building a
list by prepending or adding new children never closes a cycle; storing an
existing handle does, so use a `Shared.Weak<T>` back-edge (`.downgrade()`) or an
id. Weak back-edges do not keep a cycle alive; computed fields are not stored
edges. A function value keeps alive what it captures, so a place of function
type (or a list, option or map of them) can reach a cell of any type: a
function stored there must be a named function or a lambda whose captured
locals and parameters are themselves built in place, and a stored callback
that needs its cell captures a weak handle (`back: cell.downgrade()`, then
`back.upgrade()` inside it). A writing call on a place inside a cell
(`cell.items.push(x)`) edits the stored value under the cell's write lock, like
a field write.

That lock is not reentrant, so the edit runs nothing that may take it again. A
write that is a statement of its own evaluates first each argument, right side
or index that may lock (one that calls, branches with `if`, or reads a shared
field), in the statement's own order: an assignment's right side, then the
place's indexes; a writing call's receiver indexes, then its arguments left to
right. Then it runs the edit. `cell.items.push(make(cell))` therefore
completes, with `make`'s own writes to `cell` landing first. When such a value
reads shared state, it and the edit form one implicit transaction, so the
statement stays one atomic step. A writing call inside a larger expression
cannot run its arguments first: one that may lock is refused (E0229), and the
fix is to bind it first (`at: last(cell)`, then
`taken: cell.items.remove(at)`). See the
[bind-first test](../../Tests/Cases/SharedTransaction/SharedEditBindsLockingArgumentsFirst.fixture/run.jet).

The complete assignment place stays under that lock: `store.items[key] = value`
updates the stored map, and nested field or indexed-record writes update the
payload rather than a copied read. This also holds inside `#Transact` and through
an expert edit guard. Direct indexed `+=`/`-=` (such as `store.items[key] += 1`
or `store.numbers[0] += 1`) updates the indexed slot in place with one lookup
under the lock, stopping on a missing map key or out-of-range list index just as
the long form does; use `store.items[key, or: 0] += 1` or `get(key) ?? 0` when a
missing key should start from a default instead. See the
[compound-place test](../../Tests/Cases/SharedTransaction/SharedCompoundPlacesMatchO0O1O2.fixture/run.jet).

A `Shared.Weak<T>` link reads and
writes through `?.` directly: `kid.parent?.name` upgrades the link and reads
the field (`None` when the target is gone), and `kid.parent?.hp -= log_hit(3)`
is the `if` it means, `if kid.parent.upgrade() == .Val(p) { p.hp -= log_hit(3) }`.
With the target gone the whole write is skipped, its right side included, as
an `if` body is skipped. The opt-in lint
`link_write_skips_value` (L0209, `jet lint`) points at a right side that calls
or can fail; when that work must always happen, bind it first
(`hit: log_hit(3)`, then `kid.parent?.hp -= hit`). Its edit does that, and is
graded for review, since the work then runs every time. A `?.` write through
anything else, an optional included, is refused (E0178): it holds no link to
share the change through. On a value that is never missing (a `Shared<T>`
cell or a plain value) the fix drops the `?`, since `.` writes there every
time, which is what the guard means when its test always holds. On an
optional the fix writes out the `if` the write means, around the whole
statement: `if cell == .Val(item) { item.hp = 9 }` for a `Shared<T>?`,
`if link == .Val(item) { item?.hp = 9 }` for a `Shared.Weak<T>?`, and
`if hero.in_place() == .Val(item) { item.hp = 9 }` for another optional in a
`^` binding or a field of one, which changes it where it is held. A fallible
value gets no edit, since whether its failure ends the function (`?`) or is
handled (`!!`) is the author's choice, nor does a write whose end the
compiler does not know. A write runs on the target's write lock as a field
write on the `Shared` does. See
[`WeakFieldWrite.jet`](../../Examples/Memory/Shared/WeakFieldWrite.jet).

`?.` reads through an optional handle too: `kid.guardian?.hp` on a
`Shared<T>?` reads the field under the cell's lock, and `pet?.hp` on a
`Shared.Weak<T>?` upgrades the link it holds; either is `None` when the
handle or its target is missing. In a chained write only the last `?.` step
is the link and the steps before it read, so `kid.parent?.pet?.hp -= 1`,
whose subject `kid.parent?.pet` is a `Shared.Weak<T>?`, is refused (E0178)
with the fix `if kid.parent?.pet == .Val(item) { item?.hp -= 1 }`. A
statement `link?.path.method(args)` through a `Shared.Weak<T>` link edits as
a `?.` write does: `kid.parent?.tags.push(tag)` is
`if kid.parent.upgrade() == .Val(p) { p.tags.push(tag) }`, its arguments
skipped with it when the target is gone (L0209 points at one that does
work). A method that changes its receiver, called through `?.` on any other
optional, would change a copy of the payload, and is refused (E0178) as a
write is: `names?.push("ada")` on a `^` binding gets the fix
`if names.in_place() == .Val(item) { item.push("ada") }`. See
[`SharedOptionalHandles.jet`](../../Examples/Memory/Shared/SharedOptionalHandles.jet).

```jet
AppConfig: struct {
    name: String,
    hits: Int,
}

handle: fn(id: Int, config: Shared<AppConfig>) -> String {
    label: config.name
    "request {id} on {label}"
}

run: fn() {
    config: Shared{AppConfig{name: "jet-server", hits: 0}}
    t1: task handle(1, config)
    print(t1.join() !! panic("task failed"))
    config.hits += 1
}
```

The lock is per statement. When one statement touches a second shared value,
the ordered shared engine avoids nesting locks and therefore avoids the plain
access deadlock class. A shared value has no closure methods such as
`.read(f)` or `.edit(f)`: read and write its fields directly (E1116). A
shared value is written `Shared{x}`. The braces hold any expression, so a generic optional payload
is `Shared<T?>{Val(x.move())}`.

Expert code can hold a lock across helper calls with `guard_read()` or
`guard_edit()`. Each returns an owned `SharedGuard<T>` and releases it on every
exit. `.map(fn(value) { value.field })` narrows one guard to a field. `.split(first,
second)` is legal only when sema proves the stored field paths disjoint. Guards
are task-local and cannot be copied or sent. A public guard parameter reads by
default; `^guard: SharedGuard<T>` requires and preserves edit access. `try_guard_read()`/`try_guard_edit()`
take the guard only when the lock is free now, and `guard_read_within(limit)`/
`guard_edit_within(limit)` wait at most the `Duration` `limit`; each returns
`SharedGuard<T>?`, `None` when the lock stayed taken.

A guard moves as a read capability: a function may return one and a value may
store one, and it holds its cell until it is dropped. A lambda that captures a
guard borrows it in place, so it may be called where it is written, or bound
to a local and reached only by direct calls. A lambda that captures a guard
and may outlive the guard's scope is E0236: returned, stored in a field or a
collection, passed on by name, or handed to a task. Its type does not show the
guard, so it would keep the cell locked for as long as it lives. Capture the
cell instead and take the guard inside the lambda.

`Condition.new()` creates a wait set. `guard.wait(condition, predicate)` requires
an edit guard, registers before releasing the lock, reacquires the same lock,
and checks the predicate again. Cancellation unregisters the waiter before final
release. `notify_one()` wakes one waiter and `notify_all()` wakes all waiters.
See [`shared_guard_queue.jet`](../../Examples/Memory/Shared/SharedGuardQueue.jet)
for the bounded-queue shape.

Inside `#Transact`, writes to `Shared` values are buffered and commit atomically.
The body runs exactly once. At commit, touched values are write-locked together
in stable-address order, buffered writes are applied, and the locks are released.
Contention waits; it does not retry the body. Irreversible `Net`, `FS`, or `Exec`
effects, and package effects whose `irreversible` returns `true`, inside the body
are E0746, written there or reached through a call; move them after the
transaction or into a `#Defer(.Ok, scope: .Transact)` cleanup, which runs only
once the transaction commits.

A local value the body writes is snapshotted when the transaction starts and
restored when it rolls back. The snapshot is an owned copy, so a local the
body writes must be copyable: a write to a resource, a function value, a trait
value, or a mutable view inside `#Transact` is E0784. Undo that a snapshot
cannot express is a `#Defer(.Err, scope: .Transact)` cleanup.

Every exit other than the body's clean end rolls back, the same way on `jet run`,
`jet build` and `--release`: a failure that propagates out of the block, an
early `return`, a `break` or `skip` out of the block, a panic or trap, a
cancellation or deadline, `process.exit` and `os.stop`. Rollback restores the
snapshotted values (latest first) and drops the buffered `Shared` writes; then
the body's cleanup runs with the Err outcome (see [Scope cleanup](#scope-cleanup-defer)),
so `#Defer(.Err, scope: .Transact)` bodies run and `.Ok` ones are skipped.
A commit runs `.Ok` and `.Always` cleanup and skips `.Err`.
Cleanup that runs while a stop unwinds the frame follows the failing-cleanup
law: masked, under its own 5-second deadline, and a failure inside it is
reported under the first one after `while cleaning up, this also failed:`
while the remaining cleanup still runs. Rollback never turns a panic into a
recoverable error: after the cleanup the panic keeps propagating.
A hard kill (SIGKILL, power loss) runs nothing; the buffered writes were never
applied, so no half transaction is visible.

```jet
transfer: fn(from: Shared<Account>, to: Shared<Account>, amount: Int) {
    #Transact {
        from.balance -= amount
        to.balance += amount
    }
}
```

`Cell<T>` is the thread-confined spelling of `Shared<T>`: one cell, one access
surface, kept on the thread that made it. `Cell.new(value)` infers `T`. Field
reads, writes, and writing method calls go through the cell as they do on a
`Shared` value (`cache.hits += 1`). `guard_read()`, `guard_edit()`,
`try_guard_read()`, and `try_guard_edit()` return the same `SharedGuard<T>`
a `Shared` cell does, with its `map` and `split` projections; read guards may
coexist, an edit guard excludes every other guard, and the `try_` forms answer
`None` instead of waiting. Dropping a guard releases it on normal return, early
return, and panic unwind. A confined cell takes no lock: its guards count
readers and the one writer in the cell itself. The waiting and transaction
forms (`guard_read_within`, `guard_edit_within`, `capture`, `try_replace`) and
weak links (`downgrade`, `strong_count`, `same`) are `Shared`-only. `Cell<T>`
and any value holding one cannot cross a task, channel, `Shared`, task-group,
or parallel-adapter boundary; use `Shared<T>` for synchronized cross-boundary
state.

`Slots<T>` is a generational value store and `ID<T>` is copyable index-plus-generation
data. A value holds a relationship to a value of a store as an `ID<T>` field
(`parent: ID<Person>?`), and one value several holders share with no store is
a `Shared<T>`. The store owns each `T`; an `ID<T>` never accesses `T` by
itself, so following one names its store at every hop (`people[who].parent`).
`add` returns an ID, `slots[id]` indexes for read or write, `get(id)` gives
the value as `T?`, and a `?.` write through
it changes the entry in place or, for a missing ID, is skipped
(`people.get(id)?.hp -= 1`). `has(id)` answers whether the ID still names a
live entry of this store, and `ids()` walks live entries. Removing an entry
bumps its generation and returns `T?`.

Every store, and every copy of one, has a lineage of its own, and each entry
carries the lineage tag of the store that added it. An ID made before a copy
names the same value in both copies (each copy's writes and removals stay its
own); an ID made after a copy names a value only in the copy that made it, and
two copies never hand out the same ID. An ID the store did not make reads as
missing, like a removed one: `has` is false, `get` and `remove` return `None`,
and indexing stops, naming the other store ("this ID was made by another store
(or by a copy of this one)") apart from a removed slot. Indexing a missing ID
panics, like an array bounds failure, rather than silently reading old or
foreign storage. `add`, `remove` and `slots[id] = v` change the store, so
they need a writable binding: a changeable binding or a `^` parameter. Through
an unmarked parameter, `add` and `remove` are **E0205**.

`len()` counts the live entries. A bounded store, `Slots<T, N>`, holds at most
`N` values at once; `N` is a whole number known at compile time (anything
else is **E0119**), and an alias names it once (`Heroes: Slots<Hero, 1024>`,
`Heroes.new()`). Its `capacity()` is `N`, and its `add` gives
`ID<T> Refused<T>!`: the ID, or a `Refused<T>` (prelude) holding the value
back with its `reason`, `.Full` when the store holds `N` values, or `.Spent`
when every index `ID<T>` numbers is used (a removed slot's index is never
handed out again). Without any unbounded `Slots<T>` in the program, an
`ID<T>`'s index is the narrowest unsigned integer every bounded store of `T`
needs: 8 bits up to 256, 16 up to 65,536, 32 up to 2^32; an unbounded store,
or a store of a type parameter, keeps 64 bits. `jet inspect choices` lists
each element type's width and its cause under Layout. A library, test or
compile-time build sees no whole program and keeps 64 bits.

An element type no `remove` in the program takes from a store of (and no
generic body removes from a store of a type parameter) is add-only: none of
its slots ever empties, so its entries and IDs carry no generation, only
the store's 32-bit lineage tag (`{index, tag}`, an 8-byte `ID<T>` whenever
its index fits 32 bits), and indexing checks the index and the tag, never a
generation. The Layout row of `jet inspect choices` says which of the two
each element type has and why. A library, test or compile-time build keeps
the generation.

An element type with one lineage carries no lineage at all. That is a type
the whole program makes exactly one store of, with one `Slots<T>.new()` in
the program entry, outside every loop, in an entry nothing calls again. No
copy of that store is ever made, and no compile-time store or `ID<T>` of
the type exists. Its store holds no lineage word, and its entries and IDs
hold no stamp: an `ID<T>` is its index alone. The one store made every ID,
and its entries only grow, so indexing reads the slot with no bounds check.
A removed slot keeps its place with no value, so a live check asks whether
the value is present, and an add-only type with one lineage checks nothing
at all. The count is conservative and whole-program: anything that may make
a second lineage gives the type several. The Layout row names the lineage
count and, for several, the first cause found.

A compile-time `ID<T>` (a constant a compile-time run returns) names a slot
of a store the compile-time program made. It keeps its index and carries
lineage tag 0, which no running store mints, so it reads as missing in every
store: `has` is false, `get` and `remove` return `None`, and indexing stops
naming another store.

`T.reflect().layout` of a type that holds an `ID<E>` or a `Slots<E>` says
its guarantee is "set by the program's stores", and every read of it in one
program gives one answer. A compile-time read sees each `ID<E>` and
`Slots<E>` at the 64-bit, generation-carrying, several-lineage layout (an
ID of 16 bytes, a store of 40), and pins every element type `E` the type
holds to that layout in the program, whose Layout row then names the pin.
A run-time read of a bound record (`info: T.reflect()`, then
`info.layout.size`) answers with the program's own layout of `T`: its size,
alignment, stride and each field's offset and size.

`c.get(key)` is the one optional lookup of a list, a map, a view and `Slots`;
`c[key]` stops where the key finds nothing, so `c[key]?.` is **E0047**, whose
fix rewrites it to `c.get(key)?.`. Followed by `?.`, `get` is also a place:
`c.get(key)?.field = v` and `c.get(key)?.field op= v` evaluate the collection,
then the key, then look the element up once; only on a hit does `v` run and
the write land, with the same write access `c[key]` needs. A value that writes
or moves `c` is **E0177**, and on a type whose `get` is not one of these four
the write is **E0176**. A binding `m: c.get(key)` holds a copy. On a
collection of `T?`, `get` gives `T??`.

```jet
Player: struct {
    name: String,
    hp: Int,
    attack: Int,
    target: ID<Player>?,
}

run: fn() {
    ^world: Slots<Player>.new()
    kai: world.add(Player{name: "Kai", hp: 100, attack: 15, target: None})
    world[kai].hp += 1
    fallen: world.remove(kai) ?? return
    print("{fallen.name} hp={fallen.hp} atk={fallen.attack} has_target={fallen.target != None}")
}
```

See [`entity_world.jet`](../../Examples/Memory/EntityWorld.jet) and
[`entity_tree.jet`](../../Examples/Memory/EntityTree.jet) for generational slot
links and nested writes.

`Rows<T>` (`core.collections`) is an add-only table and `Row<T>` its 4-byte
row handle. `rows.add(v)` appends `v` and returns its `Row<T>`; `rows[row]`
reads or writes that row (`rows[row].f = v` too); `rows.f` is a read-only
`[F]` of field `f` of every row, in row order; `row.index()` is the row's
position as an `Int`; `rows.freeze()` snapshots the table. There is no remove,
insert, or sort, so a handle never goes stale and needs no generation. A handle
indexes only a table of its own row type: `Row<Node>` indexing a `Rows<Ty>` is
E0112 at compile time. `add` panics past 4,294,967,295 rows. Row fields are
meant to be scalars or `Row` handles, which a later column layout keeps one
array per field. See
[`rows.jet`](../../Examples/Collections/Rows.jet).

### Transitive memory facts

Memory floors are effect-row prohibitions, not `#Policy` settings. Sema checks
every reachable call, including dependency calls, against the function's
`!Mem.*` denial. The unbounded forms are `!Mem.Alloc` and `!Mem.Rc`; the bounded
forms are `!Mem.Alloc(above: N)` and `!Mem.Stack(above: N)`. E0921 identifies
the incompatible operation, prints the full call path, and names the denial and
its provenance; when the operation sits in another module's body, Core's
included, the report points at the denying function's own call that reaches
it. Core's bodies are checked from source like any dependency's; a call Core
makes through a `jet.runtime` door is toolchain code, not an open dispatch,
and what the door reserves is counted where Core states it (an allocator
constructor's literal capacity, at the constructor's call). An open-world
dispatch needs a sealed target set or signed
dependency summary; otherwise the strict fact is unprovable and rejected. For `!Mem.Stack(above: N)`, an executable
build (one with a `run: fn` in its entry file or an Output entry) seals its own
dispatch: a call through a trait value may run any implementation the program
holds of the method, and a call through a function value may run any function
the program takes as a value or lambda it writes that takes the call's
arguments. A library build leaves both open, since its callers may pass any
value or add implementations.

```jet
integrate: fn(e: ^Entity, dt: Float) -[!Mem.Alloc]> {
    e.pos += e.vel * dt
}
```

A public function's `!Mem.*` denial and its bound are part of its published
API row, like its effect row (`fn fill() -[!Mem.Alloc(above: 64), IO]> Int`):
callers' own denials lean on them. Removing a denial or raising its bound under
a non-major release is E1218, and adding one or lowering its bound
(`!Mem.Alloc` is lower than any `!Mem.Alloc(above: N)`) is a minor change,
E2612 under a patch release. `jet inspect expand --lens memory` lists each
denial, its bound and its proof.

`!Mem.Stack(above: N)` bounds the stack every call path may take, in bytes. Sema bounds each frame by a fixed allowance for call linkage
and saved registers plus two slots for every parameter and checked value, each
slot sized by the value's layout, and adds the deepest callee's path. In an
executable build a call through a function or trait value, or a function
value handed to other code, counts each target of its sealed set, and a
lambda's frame on top of the caller's. A path through a call cycle with no
`#MaxDepth(n)` function on it, a function or trait value in a library build, a
function value with no checked body, a trait value with no implementation, an
open dispatch or a value of unknown size, such as an unbound generic
parameter, has no bound, so the denial is E0921. Adding a function the program
takes as a value, or an implementation, can change a bound. `Mem.Stack` has no
unbounded form: `!Mem.Stack` alone is E0119. The backend checks every frame it
lays out for a function a `!Mem.Stack(above: N)` denial reaches against sema's
bound for that function, with the bounds of the bodies inlined into it added;
a frame over it is a compiler fault, an ICE (exit 101). Frames no stack denial
reaches are not checked.

`jet inspect memory <file>` prints one row per entry point of a native x86-64
executable, `name  stack N  heap N`: the program's entry and each `#Export(c)`
function, which an executable exports as a native library does. The stack is
the frames the selected code lays out added along the deepest call path; a
call through a function or trait value counts as a call of every function the
executable takes as a value. The heap is the arena bytes every call path from
the entry may reserve together by the `!Mem.Alloc(above: N)` proof. Sizes
print in B below 1024, then in KB with one decimal. A call cycle with no
`#MaxDepth(n)` function, a call through a value from outside the program, or a
heap no proof bounds leaves that cell unbounded, and a note under the table
says why, with the call path. `--json` carries exact bytes, each stack's call
path and the runtime symbols whose frames it leaves out. Only x86-64 has frame
sizes: `--target` naming another machine is refused.

`#MaxDepth(n)` on a function or method bounds its recursion: at most n calls of
it are live at once on one thread, the first call included. Call n + 1 stops with the stack overflow report, E3012,
exit 70, before its body runs. Calls that return or stop count off, so the
function may be called again. `#MaxDepth(0)` is E0930. In mutual recursion
only the marked functions are counted. For `!Mem.Stack(above: N)`, every call
cycle needs a marked function on it. Sema then counts the cycle's deepest pass
between marked calls once per call the marks allow: the sum of their n, plus
one pass when the path enters the cycle at an unmarked function.

```jet
#MaxDepth(64)
descend: fn(level: Int) -[!Mem.Stack(above: 65536)]> Int {
    if level == 0 { return 0 }
    descend(level - 1) + 1
}
```

Recursion needs no `#MaxDepth` to be safe from the stack. In a native program
or test, Core included, a body that can reach itself again, one on a call
cycle or one that calls through a function or trait value, first checks the
stack it has left. A `jet build --lib` library has no checks: its code runs
on threads its host made. When the thread's or fiber's stack runs low, the
call moves onto a fresh stack
segment mapped for it (1 MiB, each deeper segment twice the last, up to
256 MiB), and the segment is given back when the call returns. Fault reports
and backtraces walk across segments; a function shows once more at each
segment boundary, where the call moved. Only the thread's total stack, its
own stack and its segments together, has a limit: the soft `RLIMIT_STACK`
(`ulimit -s`), at least 1 GiB, at most the runtime's thread stack maximum.
Past it the call stops with E3012, exit 70. A web build cannot switch stacks:
its recursion is bounded by the engine's own stack, past which it stops with
E3012 too.

A function whose every path calls itself again can never return: no path
through its body reaches a `return` or its end without making that call.
`jet check` reports it as the tidy error **L0305** at the call, whether the
function calls itself or every path leads around a cycle of such functions
back to it. A call that may be skipped leaves a path out: one in a loop body,
on the right of `&&` or `||`, after a `?` or `!` that may leave early, or
inside a lambda.

The human aliasing rule is: while something is being changed, nobody else may be
looking at it. Foreign `read` and `write` spellings are not Jet access syntax;
they receive ordinary parse errors, apart from one narrow teaching
diagnostic.

## Access sigils

Access markers are prefix sigils on the type, not on the binding name. The
unmarked type is the enforced read default; the only explicit access sigils are
`^` for exclusive write and `^^` for take. They appear on
parameters, and a call writes `^` before each named argument it changes
(`damage(^player, 3)`) while method receivers stay unmarked (`xs.push(4)`); a
`^^` on a whole-name take argument is optional and checked when written.

| Written type | Meaning | Native lowering of a non-scalar parameter |
| --- | --- | --- |
| `T` | read; the callee cannot elevate it | shared borrow |
| `^T` | exclusive edit access | mutable borrow |
| `^^T` | ownership moves to the callee | owned value |

```jet
Player: struct {
    hp: Int,
}

damage: fn(player: ^Player, amount: Int) {
    player.hp = player.hp - amount
}

consume: fn(resource: ^^String) { print(resource) }

run: fn() {
    ^player: Player{hp: 10}
    damage(^player, 3)
    consume("resource")
}
```

An access marker composes with the optional mark: `^User?` is write access to
an optional `User`, and `^^Texture?` takes an optional `Texture`. Before a
parameter name only `self` takes a mark (`^self`, `^^self`); a receiver marked
both before `self` and on its type is E0029:

```text
Error: Jet.DuplicateAccessMarker: `self` has two access markers
  --> file.jet:7:15
    |
  7 |     bump: fn(^self: ^Counter) { self.n += 1 }
    |               ^^^^
 Why: The write-access marker `^` before the parameter name conflicts with the write-access marker `^` on its type; a parameter can declare only one access marker
 Fix: Keep one access marker on the type or receiver and remove the other
```

The marks outside signatures are a receiver or argument mark at a writing call
(`^buf.push(x)`, `fill(^xs)`), the changeable-name mark (`^count: 0`), and
`task ^^name`. A write window is a method, not a mark: `edit:
values[2..3].in_place()` binds a window, and `if shape.in_place() == { … }` is
a match that writes into its subject. `&` and `&&` are only
operators.

`.copy()` is a method call, not an access marker. Raw-pointer access (`p.*` or
prefix `*x`) is a separate `#Unsafe`-gated mechanism. It does not change the
parameter-access table.

## Boundary crossings

Nothing foreign becomes a Jet value silently. Every crossing names its schema and
leaves its fact. A boundary feature must occupy one row and state its time,
schema, checker, evolution, and fact. A proposal that needs a new row or column
returns to design review instead of creating a second boundary mechanism.

| Time | Schema named by | Checked by | Evolves by | Fact left |
| --- | --- | --- | --- | --- |
| comptime — literal | the DSL type its text head names | the type checker and E2712 | source edits | the typed source expression; no runtime origin is needed |
| build — manifest | the closed manifest vocabulary | manifest validation and registered errors | editions and explicit manifest changes | parsed manifest identity and its provenance |
| build — dependency | the lockfile entry and content hash | E1204 hash verification and the trust gate | re-resolution, lockfile update, or edition change | locked bytes, hash, and trust decision |
| link — foreign signature | the binder descriptor | the language binder and link checks | explicit rebind or descriptor change | the foreign effect leaf and link provenance |
| run — wire value | the target type and its codec | typed decode and `FieldError` values | named migration steps | the origin fact until successful typed decode |

The instances use the same grid. Each names one cell: a grid row, written as
its time and name (`build / manifest`), or a column that every row carries
(`every row / Fact left`). A new boundary feature adds its own instance row
naming one cell, and the [spec links guard](../../Tests/Guards/spec_links.jet)
refuses a row that names no cell or a second row for one feature:

| Instance | Grid cell | Existing rule |
| --- | --- | --- |
| literal | comptime / literal | E2712 rejects DSL bodies their type's `parse` refuses |
| manifest | build / manifest | the manifest vocabulary names accepted fields and manifest diagnostics reject other shapes |
| dependency | build / dependency | E1204 binds resolved bytes to the lockfile hash; trust commands record the grant decision |
| link | link / foreign signature | a foreign declaration has one binder descriptor and one effect leaf |
| schema binder | link / foreign signature | the schema binder turns a JSON, CSV, SQL DDL, XML, or proto schema into visible Jet source, hashed and stamped in its header |
| wire | run / wire value | serialization and encodings use `Dyn` and one typed codec path |
| validation | run / wire value | validation accumulates `FieldError` values; decode failures have the same shape |
| migration | run / wire value | migrations apply named schema operations transparently through typed decode |
| fact | every row / Fact left | dataflow facts stay in the shared sema ledger |
| trust | build / dependency | trust grants make authority explicit, reviewable, and revocable |
| error | every row / Checked by | registered E-codes, `FieldError` values, and typed foreign errors name what failed and its repair path |

The grid is a planning and proof obligation, not a runtime layer. Sema owns
checks and facts; the Prelude owns runtime boundary meaning. Native
and interpreter paths marshal the same typed result and fact semantics. A
boundary with a runtime path must preserve the same cell through AOT, the
default `jet run`, and interpreter execution.

## Effect system

This section defines effect inference, authority, and the checked tooling that
exposes those facts. It is for authors of functions and packages, and for tools
that consume checked programs. Executable truth lives in the [effect
table](../../Compiler/Prelude/Effects.jet), [syntax
tables](../../Compiler/JetFoundation/Data/Syntax/), [sema effect
checker](../../Compiler/JetSema/Source/Sema/Effects/), [inspect
projections](../../Compiler/JetCLI/Source/CLI/Expand.jet), and [expand
tests](../../Tests/Cases/CLIPartsExpand/).

Every function has an **effect set**: the ambient powers exercised by its body,
such as filesystem, network, clock, or process access. Jet infers the set,
propagates it through calls, and erases it before code generation. An empty set
is purity; effects are not runtime values, handlers, or monads.

### One rule on every rung

Every place that holds code is a *rung* with an effect row: a `#FX` block or
lambda, a function, a trait, a type, a module (an inline module, a file head,
and the file where the module is declared), the package and the run. A
written row is a ceiling (`FS, IO`: at most these) plus denials (`!Net`:
never this, including through calls). The checker proves that what code
reaches fits every ceiling above it and meets no denial above it. Rungs
compose from the outermost inward: the nearest rung is checked first, a
denial anywhere above always wins, and a row written inside a ceiling may
only narrow it. Only the package and the run grant; every other rung only
restricts.

There are three spellings, all one list syntax. A function and a function
type carry the row in the arrow: `-[FS.Read]> String`, `-[]>` for pure, and
`fn(T) -[Net]> U`. Every other rung inside a package writes `#FX(...)`: above
a module, a struct, an enum, a trait or a file's `use` lines, or around a
block as `#FX(...) { ... }`. Inside the list, `!E` denies and
`Mem.Alloc(above: N)` bounds a denial. `#FX()` is the empty cap, so the code
under it is pure; a bare `#FX` with no list is refused (E0785), with a fix that
adds the empty parentheses, and so is an `#FX:` line in a declaration's body,
with a fix that moves the cap above it, or into the arrow row for a function,
whose cap is its row. The package writes
`authority: { allow, deny, grants }`,
and the run takes the same rights through `--allow`, `--deny` and `-A`.

A row nobody writes is inferred: a function's from everything its body
reaches, a type's from its methods, function fields and held types, and a
dependency's from its code (along with pass-through parameter positions),
recorded in the lock. So a program with no rows checks and runs, and an error
appears only where someone wrote a limit or a grant is exceeded. Each such error
has one registered code, with its what, why and fix text and a worked example,
in the [diagnostics registry](../../Compiler/Prelude/Diagnostics.jet)
(`jet explain E0749`). The examples in
[`Examples/ErrorsAndEffects/Effects`](../../Examples/ErrorsAndEffects/Effects/)
show every rung, each with golden output: `Effects.jet` (no rows),
`Pure.jet` (functions), `EffectHigherOrder.jet` (function types),
`TraitCap.jet`, `TypeCap.jet`, `ModuleCap.jet`, `FileScope.jet`,
`LibraryEffect.jet` and `EffectAuthority.jet` (the package).
`EffectSpellings.jet` shows the three spellings side by side with the
`State`, `Context.Read` and ambient rows, `EffectLeaves.jet` the
`Read`/`Add`/`Replace` leaves and `#Repeatable` as `jet inspect rights`
reports them, and `FFIBridge.jet` the `FFI` root under `!Unsafe`.

### Effect names and declarations

The thirteen grantable roots are `Net`, `FS`, `IO`, `DB`, `Time`, `Rand`,
`Env`, `Exec`, `Log`, `GPU`, `FFI`, `Browser`, and `Secret`. `State` and
`Context` are roots too, and need no grant (see below). A root with declared
leaves is closed; a root without them may take user-chosen dotted leaves.
Descendants are checked by tree ancestry, so a bound on `FS` covers
`FS.Read`. The Prelude declares its leaves in
[Compiler/Prelude/Effects.jet](../../Compiler/Prelude/Effects.jet):
`Net.Read`, `Net.Add` and `Net.Replace`; `FS.Read`, `FS.Add` and
`FS.Replace`; `Env.Read` and `Env.Replace`; `State.Read` and `State.Replace`;
`Context.Read`; and `Time.Wait`. A `Read` leaf only reads kept data, an `Add`
leaf adds new data without touching what is there (creating a file that
must not exist, appending, making a folder), and a `Replace` leaf may
overwrite or remove it (writing or truncating a file, removing, renaming).
Sibling leaves never cover each other: `FS.Add` does not cover `FS.Replace`.

`FFI` is the one root for calls into foreign code, and it is a kind of
`Unsafe`. A binding package declares its language as its own kind of `FFI`
(`#Effect(parent: FFI)` on `FFI: trait {}`), named through the package like any
package effect: `c.FFI`, `python.FFI`. Write `python.FFI` once: its place under
`FFI` and `Unsafe` in the provider tree implies `Unsafe`, so denying `Unsafe`
(`!Unsafe` or `-[!Unsafe]>`) rejects foreign calls while `FFI` stays grantable.
A grant of `FFI` covers every language, a grant of `c.FFI` or `python.FFI`
covers that language only, and `FFI("<lib>")` or `python.FFI("<lib>")` narrows
a grant to one library.

The compiler builds in the **machine effects**: `Net`, `FS`, `IO`, `Time`,
`Rand`, `Env`, `State`, `Context`, `Exec`, `GPU`, `FFI`, `Browser`, `Panic`,
`Mem`, and `Unsafe`
([Compiler/Prelude/Effects.jet](../../Compiler/Prelude/Effects.jet)). `DB`,
`Log`, and `Secret` are Core's **service effects**, declared in
[Core/Effects/Effects.jet](../../Core/Effects/Effects.jet) with `#FX(…)` above
each one naming the machine effects it relies on: `DB` (with its cases
`DB.Read`, `DB.Add`, `DB.Replace`, and `DB.Schema`) on `Net` and `FS`, `Log` on `IO`, `FS`, and `Net`,
and `Secret` on `Env`, `FS`, and `Net`. A row that names
a service effect may also do what its list names, so a `-[DB]>` function may
read a file; a body that reaches anything else is E0740. A service effect is
a bare name everywhere. Denials keep checking what a body really reaches, so
a `-[!Net]>` function may call a `-[DB]>` function over a local SQLite file,
while one that calls a driver that reaches the network is E0749.

The Prelude writes each effect as a type implementing `Effect`, recognized by
its in-body `impl Effect { … }` block. A struct is a root with no members; an
enum is a closed family whose cases are its leaves. `irreversible: fn(self) ->
Bool` says which effects a `#Transact` rollback can't take back, per case:

```jet
FS: enum {
    Read,
    Add,
    Replace,

    impl Effect {
        irreversible: fn(self) -> Bool { self == .Add || self == .Replace }
    }
}
```

An `FS.Read` call inside `#Transact` is allowed; an `FS.Add` or `FS.Replace`
call is E0746.
An effect also declares its access class with `access: fn(self) -> EffectAccess`,
returning `.Reads`, `.Adds`, or `.Replaces` (or an ordered `if { ... }` arm
table over its cases; omitted `access` defaults to `.Reads` or inherits from
`parent:`). `Reads` only looks at kept data (including `Log` and `IO` output,
which record the run rather than modifying kept state); `Adds` creates new data
without overwriting existing data; `Replaces` overwrites or removes existing
data. Irreversibility (`irreversible: fn(self) -> Bool`) stays separate: an
operation may be `Adds` and irreversible (sending a message) or `Replaces` and
reversible (a transactional database update).

Repeatability is a separate checked operation fact, marked with `#Repeatable`:
read-only functions are automatically repeatable; leaf primitives audit their
promise with `#Repeatable("reason")`; checked `#Repeatable` functions are
refused (E0778) if they reach a non-repeatable callee; and `#Repeatable(key:
expr)` deduplicates retries using a key built from stable parameters and
constants (E0779 when the key reaches `Rand` or `Time`). Keeping repeatability
on operations rather than effect leaves preserves distinct idempotency for
operations that share a leaf (such as overwriting a row vs. incrementing it
under `DB.Replace`), while
[Tools/Agent/RepeatableCensus.jet](../../Tools/Agent/RepeatableCensus.jet)
generates the Core mutating-boundary review census from the canonical effect
declarations so every `Adds`/`Replaces` Core boundary and its `#Repeatable`
audit status stay visible and verified. Retried `#App.Job` methods
(`retries > 0`) and `#Retry` scopes must guard every reached non-repeatable
operation (including bare non-transactional `DB` writes, `State.Replace`,
escaping child tasks, `Net`, `FS`, `Exec`, and mutating package effects) with
`#Repeatable`, `#Repeatable(key: ...)`, or `app.enqueue`, unless a job opts
into duplicate delivery with `#App.Job(at_least_once: true)` (E0780). Work
proven inside a single-attempt atomic rollback scope (`db.transaction` for
database operations, or `#Transact` for `Shared` memory) with no escaping
non-transactional writes is automatically exempt because failed attempts roll
back uncommitted writes without needing a redundant idempotency key. A package
effect counts as irreversible in `#Transact` (E0746) when its `irreversible`
returns `true`. A function that reaches a package effect, written in its row or
only through a callee, takes that effect's declared access class.

HTTP route handlers follow the method's semantics (RFC 9110). A `GET`, `HEAD`,
or `OPTIONS` handler is safe: one that reaches an effect that `Replaces` kept
data is E0781, and so is one that reaches an `Adds` effect unless its marker
says `side_adds: true` (`#Server.Get("/visits", side_adds: true)`), which lets
it add new data but never replace it. A `PUT` or `DELETE` handler is
idempotent: every effect it reaches directly or through a callee must be
repeatable, so a non-repeatable callee is E0786; mark an audited leaf
`#Repeatable("reason")`, key it, defer it with `app.enqueue`, or serve the work
from `POST`. Both rules cover `mux.get`/`mux.put`/… closures and `#Server.*`
methods alike, and both leave the bare `Net` transport root and in-memory
`State`/`Context` out of the count.

`jet run --preview <file>` inspects the entry without running it, lists every
`Adds` and `Replaces` effect the run would reach (highlighting `Replaces`),
including package effects reached only through a callee, and emits derived
MCP `ToolAnnotations` (`readOnlyHint`, `destructiveHint`, `idempotentHint`,
`openWorldHint`) from the checked effect classes and repeatability fact
(`jet inspect rights --json` and `EffectAccess.tool_annotations` expose the same
annotations; `jet inspect rights` also lists each reached package effect with
its access class and irreversibility). Compile-time reflection reads the same
facts: `EffectInfo.access` and `FunctionInfo.repeatable` count the package
effects a function reaches.

An effect is a type that implements `Effect`, in its body or in an
`impl Name.Effect { … }` block beside it in the same file, which joins the
type as if the body held it; a second block is E0908. `effect` is not a
declaration word: a `Log.Audit: effect` line is the ordinary E0003 parse
error, and `Audit: struct {}` with `impl Audit.Effect { parent: Log }`
declares a package effect that is a kind of `Log` (see the package-effect
paragraph after the E0757 entries).

A root that has declared leaves is closed: the Prelude's own leaves
(`FS.Read`) and an effect family's cases (`Query.Read`) are the only dotted
names under it. A dotted use under a closed root must name one of them
(E0750); a bare root remains valid, and a root with no declared leaves
remains open. The same rule applies to function effect rows, `#FX`, and
package effect budgets. Declarations have no runtime representation. An
unknown root is a language error, not a new effect.

A package writes its own effect the same way, as a *library effect*: a
struct or enum that implements `Effect`, with `#FX(…)` above it naming the
kernel effects it relies on:

```jet
#FX(Net)
Query: enum {
    Read,
    Write,

    impl Effect {}
}

count: fn(sql: String) -[Query.Read]> Int { sql.len() }
```

A row that names a library effect, or one of its cases, may do what its
list names and nothing else: a body that reaches another kernel effect is
E0756. Inside its package the name is bare; elsewhere it is qualified by the
name the package is imported under (`graph.Query`), and the bare name there
is E0119. Denials keep checking what a body really reaches, so
`-[!Net]>` blocks a call into `Query`'s network work. A function uses a
library effect when its row names it or one of its cases, so
`-[!graph.Query]>` blocks every call that reaches such a function, and
`-[!graph.Query.Write]>` only those that reach `Query.Write` or `Query`
itself; either is E0749. The list above a library effect holds no `!`
entries (E0757).

A *package effect* is a library effect that is a kind of another effect. Its
`impl Effect` block names the parent with `parent:`:

```jet
Audit: struct {
    impl Effect {
        parent: Log,
    }
}

record: fn(event: String) -[Audit]> { log.info(event) }
```

The parent is an open Prelude effect (a struct such as `Log`, not an enum
family such as `FS` and not a deny-only row) or another library effect
without cases that the module can name, and following parents ends without a
cycle; otherwise the declaration is E0758. A row that names the kind may do
what its parent may; a `#FX(…)` above it may narrow that, and one that widens
it is E0758. The kind takes the parent's irreversibility unless its own
`impl Effect` block gives one. Denying the parent denies every kind of it:
`-[!Log]>` blocks a call that reaches a function whose row names `Audit`, and
`-[!audit.Audit]>` one whose row names a kind of `audit.Audit`; both are
E0749. A row that names one kind allows only that kind and the kinds of it:
two packages may each declare an `Audit` kind of `Log` without clashing, and
a function whose row names `audit.Audit` and that reaches `billing.Audit` is
E0759 unless its row also names `billing.Audit` or `Log`.

A library effect that is a struct with fields has *values*. A row may name
one value by giving every field a literal, `-[Bucket{name: "photos"}]>`, and
the bare type `-[Bucket]>` names every value:

```jet
Bucket: struct {
    name: String,

    impl Effect {}
}

upload: fn() -[Bucket{name: "photos"}]> {}

sync: fn() -[Bucket]> { upload() }
```

A value covers only itself: a function whose row names values of an effect,
and not the bare effect, may reach only those values, so `upload` calling
`sync` (every value) or a `Bucket{name: "logs"}` function is E0740. The
field order doesn't matter. Each field is a `String`, `Int` or `Bool` and
gets one plain text, integer, `true` or `false` literal; a field left out,
one the effect doesn't declare, a literal of another type, or a value of a
Prelude effect is E0119. Denying a value denies the bare effect, which names every value,
and denying the bare effect denies every value (E0749).

The ambient effects are `Mem.Alloc` and `Panic`: every function may allocate
and may stop with a panic, so an empty row `-[]>` admits allocation, heap
copies and panic facts, and no row or grant lists them. They stay visible to
diagnostics and denial facts, and a denial still refuses them. `Panic`,
`Mem` (`Mem.Alloc`, `Mem.Rc`, `Mem.Stack`), `Time.Wait` and `Unsafe` are
deny-only: a policy may refuse them but never grants them. A deny-only entry
written in a package's `allow` list is refused, with a fix that deletes it;
it is never turned into a denial or silently dropped. Effects such as `IO`
still violate an empty ceiling.

Reading the task context in source is `Context.Read`: a function that reads
`context.<field>` (including `context.get(key)`) reaches it on every tier,
so a `-[]>` function that reads `context.deadline` is E0740. Its input is the
task's current context record, which the code reads where it runs, not a
parameter its caller passes. A `#Memo` function may still read the context,
and its cache is keyed on the values it reads.

Module state is the `State` root. Reading a module `Shared` holder's value, a
module `Cell`, or a `^name` or `#Persist` mutable module binding, itself or
through any function it calls, reaches `State.Read`: the value can vary
between calls with the same arguments. Changing one reaches `State.Replace`:
the change outlives the call. A cell reached through a read parameter,
`self`, an alias or a lambda capture may be such a cell, so writing it,
taking its `guard_edit()` lease included, reaches `State.Replace` too. The
function's own locals, a cell it builds (`Shared{…}`, `Cell.new(…)`), and a
`^` parameter its caller lends for writing stay free to change. A `-[]>`
function that reaches either leaf is E0740 naming the leaf and the read or
write that reaches it; declare `-[State.Read]>` or `-[State]>`, or pass the
needed global value in as a parameter instead. A written row that leaves out
only `State` leaves is E0740 at that read or write too, and `jet fix` adds the
leaf to the row (`State` when it leaves out both). `State` and `Context.Read`
need no grant: they appear in rows, ceilings and denials, and never in the
run notice. Interactive
debugger and `--pure` evaluation probes run under `State.Read, Context.Read`,
so inspecting live module globals stays possible.
`Mem.Alloc(above: N)` and `Mem.Stack(above: N)` are the parameterized
memory-denial spellings. An explicit memory, waiting, or panic denial still
rejects a reachable operation.

`Unsafe` is a deny-only row too: it is the fact that a function reaches
`#Unsafe` code. A function that opens an `#Unsafe` gate itself (an
`#Unsafe` block or an `#Unsafe` function) records it, and every function that
can call it inherits it; a foreign call reaches `FFI`, which is a kind of
`Unsafe`, and an open-world call outside Core reaches `FFI` as well, so an
opaque callee fails closed. Core's own gates are vetted and sealed, so
calling Core never reaches `Unsafe`. `-[!Unsafe]>`, a cap's `!Unsafe`,
`authority: { deny: [Unsafe] }` and `--deny Unsafe` each refuse every such
path, foreign calls included, with E0749, which prints the call path to the
function that opens the gate and the gate's `file:line`. `Unsafe` never has
to be granted. `FFI` is grantable, so a package that allows `FFI` and denies
nothing may call foreign code, while one that denies `Unsafe` may not.

The effect list below is the one list of effect roots: one row per root that
the three effect sources declare (the machine effects, Core's service effects
in Core/Effects/Effects.jet, and the metaprogramming effects in
Core/Compiler/Meta.jet), in their canonical order, saying what the root
covers. The roots keep their short words: `FS`, `Rand`, `Env` and `Exec`
beside `Time` and `Browser`. Core operations record
these roots, and keep a more precise leaf when the operation supplies one.

| Root | What it covers |
| --- | --- |
| `Net` | `core.net`, `core.http`, and port watchers, as `Net.Read`, `Net.Add` and `Net.Replace` |
| `FS` | `core.files` and file watchers, as `FS.Read`, `FS.Read.Include` (compile-time file includes confined to declared input roots), `FS.Add` and `FS.Replace` |
| `IO` | `print`, `eprint`, input, and terminal operations |
| `Time` | ambient clock, zone, sleep, and timer operations; `Time.Wait` is the deny-only wait |
| `Rand` | ambient random operations |
| `Env` | `core.sys` environment operations: `Env.Read` reads, `Env.Replace` sets and unsets |
| `State` | reading (`State.Read`) or changing (`State.Replace`) module state; needs no grant |
| `Context` | reading the task context in source (`Context.Read`); needs no grant |
| `Exec` | argv, process, command, pipeline, and process watchers; `Exec.Args` and `Exec.Exit` |
| `GPU` | graphics and game operations |
| `Browser` | browser or DOM provider operations |
| `Panic` | deny-only: code that can stop with a panic |
| `Mem` | deny-only: allocation, reference counting, and stack use (`Mem.Alloc`, `Mem.Rc`, `Mem.Stack`) |
| `Unsafe` | deny-only: reaching `#Unsafe` code or foreign code outside Core; its kind `FFI` marks a call through a foreign-language boundary and stays grantable, with one package kind per language (`c.FFI`) |
| `DB` | database operations; queries refine to `DB.Read`, inserts to `DB.Add`, updates and deletes to `DB.Replace`, and migrations (`db.migrate`) to `DB.Schema` |
| `Log` | `core.log` operations |
| `Secret` | decrypted repository-secret reads |
| `Meta` | compiler operations of library code running inside the compiler: the deny-only marker roles `Meta.Note`, `Meta.Check`, `Meta.Generate` and `Meta.Wrap`, and the expert `Meta.Rewrite`, `Meta.Code` family and `Meta.Host` |

Database operations carry three safety layers on top of `DB.Read`, `DB.Add`,
`DB.Replace`, and `DB.Schema`. A `SQL` value is exactly one statement, and its
record names its statement class (`Query`, `Mutation`, `Schema`, or
`Dynamic`), its dialect, template, bindings, effects, result kind (`Rows` or
`Count`), provider and schema identities, its audit, and its all-rows intent.
A `SQL{…}` literal's class is read from its statement when it compiles: a
reading statement is a `Query`, a row change is a `Mutation` (one with
`RETURNING` also returns rows), and any reachable table or setting change is a
`Schema` statement; transaction control and several statements are refused.
Each database method takes only the classes it can run — `query`/`query_one`
take rows-returning statements, `live` takes a `Query`, `execute` takes a
`Mutation`, and `db.migrate` takes `Schema` steps — refusing a literal written
as the method's argument at compile time (E2728 at the method's name) and any
value's class when it runs. Decoding a `SQL` value
runs the statement checker again and refuses a record whose facts its text
does not have
([Tests/UI/sql_class_mismatch.jet](../../Tests/UI/sql_class_mismatch.jet),
[Tests/Cases/SQL/statement_class_enforcement_and_transport.case](../../Tests/Cases/SQL/statement_class_enforcement_and_transport.case)).
A literal `UPDATE` or `DELETE` must carry its own `WHERE`; `WHERE true` spells a
change to every row
([Tests/UI/sql_missing_where.jet](../../Tests/UI/sql_missing_where.jet),
[Tests/Cases/SQL/guard_missing_where_and_all_rows_intent.case](../../Tests/Cases/SQL/guard_missing_where_and_all_rows_intent.case)).
A `Query` literal handed to `query`, `query_one` or `live` inside a loop over
database rows (a list of `[String:DBValue]` rows or a typed table's `Query`)
is the L0308 warning: each row costs one more query
([Tests/UI/sql_query_in_row_loop.jet](../../Tests/UI/sql_query_in_row_loop.jet)).
`SQL.raw(text, omit_where: false)` is the one audited raw-SQL escape: it requires
an `#Unsafe("…")` region, makes a `Dynamic` statement whose audit survives
transport, and is checked each time it runs; raw text without `WHERE` changes
every row only with `omit_where: true`
([Tests/UI/sql_raw_requires_gate.jet](../../Tests/UI/sql_raw_requires_gate.jet),
[Tests/Cases/SQL/raw_gate_and_transport.case](../../Tests/Cases/SQL/raw_gate_and_transport.case)).
The schema route `db.migrate` requires `DB.Schema`
([Tests/UI/db_schema_authority_required.jet](../../Tests/UI/db_schema_authority_required.jet),
[Tests/Cases/SQL/schema_authority_routes.case](../../Tests/Cases/SQL/schema_authority_routes.case)).

A call to an opaque `#Import rust` or C function contributes the maximal effect
set because the checker cannot inspect its body. This keeps inference sound
without attempting to read foreign code. Deterministic constructors such as a
seeded `Clock` or `RNG` carry no ambient effect; reading ambient time or
randomness still does, except where the runtime or Core reads the host under
another effect's row. Keyed splitting on a seeded `RNG` (`rng.split(key, …)` or
`random.rng(seed, key…)`, where each key is an `Int | String`) is likewise pure
(`Never!`, immutable `self`, no `Rand` effect): the derived child stream depends
solely on the parent's root seed and the ordered, type-tagged key sequence,
never on call order, prior draws, task scheduling, or compilation tier, and
folding keys one step at a time makes nested splits associative
(`r.split("chunk", x, y)` equals `r.split("chunk").split(x).split(y)`). Keyed
splits use ordinary method and variadic call syntax, so existing editor grammars
(`Tools/Editors/jet.tmGrammar`) cover them without new keywords.
[Host reads under another effect](Reference/host-reads.md) lists each such
read. One example is the resolver's `/etc/hosts` read under `Net`. The page
also says how each read is classified, and a row or a denial covers a read
only as that page says.
The opaque Rust bridge example `Examples/Interop/FFI/FFI.jet` therefore
declares the complete maximal grant, including `Secret` and `Time`; its base64
operation is unchanged, and this grant does not assert that the foreign body
actually reads either capability.

A read that only makes a collision-avoiding name, finds the program an `Exec`
call starts, or inspects the running process belongs to the calling
operation's effect. The temporary-name and atomic-write
reads are part of the writing call's `FS` effect (`FS.Replace` for an atomic write), the `PATH` lookup is part of `Exec`, and
`/proc/self` reads are part of whatever call makes them. A name such a read
makes is unspecified, so it differs from run to run. Reading the `/proc` entry
of a child that an `Exec` call started, to enforce that call's memory or
open-file limit, is part of `Exec` too, and the typed limit errors stay. The vault write lock reads no process entry: it is a
kernel lock, released when its writer exits. Any other host read either fits
these rules or declares its own effect.

For example, interpolated `print` in
`Examples/Basics/FirstHourExpert.jet` records both `IO` and the
`Mem.Alloc` needed for its fresh `String`; `core.process.args()` records the
`Exec.Args` leaf, while starting a process records the `Exec` root. A Core
call with a precise leaf under its own root records only that leaf, so
`files.read` requires `FS.Read`, `files.append` requires `FS.Add` and
`files.write` requires `FS.Replace`; the root still covers all three.
Application authority reads these sema facts and never
alters them.

### Effect scopes

An effect argument names a scope from Core's scope kinds: a folder
(`FS.Read("templates/")`), a host (`Net("api.example.com")`), a device
(`GPU("npu")`) or a C library (`FFI("z")`, see "C ABI"). The argument
is one plain string, with no interpolation,
quote or backslash; `Mem` and `Panic` take none. One covers rule
(`Compiler/JetFoundation/Source/Policy/EffectScope.jet`) decides coverage for
effect rows, denials and run grants, from three fixed laws:

- A path covers by whole components after normalization: `templates/` covers
  `templates/home.html` but not `templates2/`, and `templates/../secret.txt`
  is `secret.txt`. A `..` kept above a relative start never climbs into a
  scope: `..` does not cover `../..`, nor `.` cover `../a`.
- A host covers by exact match after lower-casing and dropping one trailing
  `.`: `api.example.com` never covers `evilapi.example.com`. Every other byte,
  whitespace too, is part of the host. Internationalized names are compared
  as written.
- Any other argument covers by equality.

These laws have one implementation, the runtime's (`jet.runtime.authority`'s
`covers`): the checker's rows, grants and denials, `--allow` and `--deny`, the
runtime's Authority values (`with`, `without`) and its effect-scope checks all
answer by it, and one normalization table pins its answers.

A bare effect covers every scoped instance of itself and its leaves, so `FS`
and `FS.Read` both cover `FS.Read("assets/")`. A scoped effect never covers
the bare one.

`authority.with(right)` keeps only a right the authority already holds: one
of its held rights must cover `right`, or there is nothing to narrow to.
When the checker can see both the rights the authority holds (an
`Authority.workspace()` or `Authority.from_rights([…])` bound with `:`, a
`with` or `without` of one, or the handle of a `#FX(…)` head that lists only
vocabulary effects) and the requested right (a string literal), and none
covers it, the call is E0712
`EffectWithoutAuthority` at the requested right: `jet check`, `jet build` and
`jet run` refuse it and nothing runs. Otherwise, as for a parameter, a
constant or a right built at run time, a `with` none of the held rights
covers stops the program with the registered E0712 stop at the asking line,
exit 70.

A call names its scope through a constant argument. The `core.files`
functions that read or write the one path their first argument names, such
as `read`, `read_bytes`, `open`, `append`, `write` and `create`, need the
`FS` leaf their row declares (`FS.Read`, `FS.Add` or `FS.Replace`) scoped to that path when it is a string literal. The compiler
reads this off each declaration: a top-level `core.files` function whose
first parameter is `path` and whose row declares one `FS` leaf publishes it.
`files.read("assets/logo.txt")` needs `FS.Read("assets/logo.txt")`. An
interpolated literal names the folder its constant text ends in, so
`files.read("assets/{name}")` needs `FS.Read("assets/")`. `http.get` with a
constant URL host needs `Net` scoped to that host. A path known only at run
time names no scope and needs the bare effect.

```jet
load: fn() -[FS.Read("assets/")]> String IOError! {
    files.read("assets/logo.txt")!
}
```

A row with a scope is checked at build time: a constant path outside it is
E0740, and so is a run-time path, since the bare need is outside every scope.
A denial (`-[!FS.Read("secrets/")]>`) refuses each need it covers with E0749;
a need that only overlaps it, such as `FS.Read("assets/")` under a denied
`assets/private/`, builds. Run grants (`--allow`, `--deny`) use the same
spelling and rule, and a mediated call checks its run-time path against them
(see "Application authority").

A constant prefix proves where a call starts, not where it lands:
`files.read("data/{name}")` with `name` set to `../secret.txt` leaves
`data/`. So a closed written row with a scoped `FS` or `Net` entry is also
mediated at run time, at every optimization level. While the function runs,
its row is in force, for every callee and every task it spawns. Each file a
`core.files` path call reaches, and each host an `http.get` reaches,
including every redirect hop, is checked before the system call or the
lookup against every row in force. A file is resolved as the kernel resolves
it: from the working directory, with each link of its existing part followed
(a call that acts on a link itself resolves only its folder) and `..`
applied. A scope's folder is resolved the same way and covers by whole
components. A row that allows some effect of the resource's root (`FS` or
`Net`) must allow one covering it, else the call fails with E0740. A denial
in the row that covers it fails the call with E0749. The failure is the
call's own error, `IOError.PermissionDenied` with the refusal as its cause,
or `HTTPError.Policy` with the refusal as its reason, and the call does
nothing. A path replaced between the check and the system call is the
kernel's to confine (`--allow`, Landlock). An open row (`..E`), the listed
scopes of a library effect and value scopes (`GPU("npu")`) stay build-time
only. An inline loop body runs under its function's row.

### Application authority

Every effect is allowed unless code denies it. With no
written authority, `jet run` grants every effect. Before the program's first
instruction it prints one notice on stderr that names the program's inferred
effects in plain words:

```text
note: tool.jet reads files and uses the network (-A hides this)
```

The list is sema's row for the entry: it follows calls and every
function the program takes as a value, so a function reached only through a
value still lists its effects. An open-world call (a C binding no descriptor
owns, an unannotated foreign call) lists `FFI`, whose words say the program
"calls native code, which can do anything". `Exec` reads "starts other
programs, which this list does not limit". The floor, `IO`, `Mem.Alloc` and
`Exec.Args`, is never listed, and neither are the deny-only rights (`Panic`,
`Mem`, `Time.Wait`, `Unsafe`), nor `State` and `Context.Read`, which need
no grant. The floor covers output, ordinary allocation and argument
reads, and carries no power the shell has not already given the process. It
never covers the `Exec` root, which also starts processes. Two more basics
need no grant beyond the `FS` effect their call already names: reading a
path the command line designates (below), even in a run whose reads are
confined, and the run's own temporary folder (below). Neither is a floor
right: the notice still names the `FS` effect, a designation never grants
writing, and a `deny` refuses both.

The notice repeats whenever the effect set changes, and only then. Jet
records the last effect set it named for each entry under
`$XDG_STATE_HOME/jet/effects` (or `$HOME/.local/state/jet/effects`), keyed by
the canonical entry path. A rerun with the same set prints nothing; a rerun
whose set changed, from the program's own code or from a dependency, prints the
notice again. A pipe, a shell loop or CI dedups the same way a terminal does;
when the state store can't be written, the notice prints on every run. `jet run --json`
carries the same effect list as structured detail: one `run.effects` status
on stderr whose `effects` field lists the noticed rights, beside
`required_effects`, on every run with an effect to name.
`-A` (`--allow-all`) acknowledges every effect and hides
the notice. `--allow R` acknowledges `R`, leaving it out of the notice; a
scoped right still confines the run through the host sandbox, and so does
the same right in the package's `authority.allow` row. `--allow
'FS.Read("data/")'` confines the run's reads to `data/`, and `--allow
'FS.Replace("data/")'` its writes: a write anywhere else, a file the command
line designates included, is refused. A run confined this way writes no
other path, its own temporary folder included.
An unscoped `FS`, `FS.Add`, `FS.Replace` or `-A` leaves writes unconfined.
`--deny R` wins over every grant: a run that reaches a denied effect stops
with E1803 before host state changes. A host read that runs under another
effect's row is denied only as [host-reads.md](Reference/host-reads.md)
classifies it. `--deny FS.Read`, for example, does not stop the reads that
page places under the operation making them: the resolver's `/etc/hosts` and
`/etc/resolv.conf` under `Net`, the `/proc`, `/sys` and `/etc/group` facts
`core.sys` reads under `Env`, the running process's own `/proc/self` entries,
and the `/proc` entry of a child an `Exec` call started, read to enforce that
call's memory or open-file limit.

A written authority row is a ceiling. This holds for an `authority` row in
`package.jet` or in a script's inline `package: { … }` block, a module's
`#FX`, a type's `#FX`, and a function's `-[…]>` row. Reaching an effect
outside a function row is E0740. Reaching an effect outside a package row or
a module's or type's `#FX` is E0749. All are reported by `jet check`, `jet build` and
`jet run` with the call chain, before anything runs. The floor stays inside
every ceiling, and a floor right leaves only through an explicit `deny`. The
effects the entry package's
rows list are acknowledged and leave the notice, so a program whose package
row covers what it reaches prints no notice. A `deny`, whether on a package,
module, type or function, prohibits the denied effects for everything inside
it, transitively, exactly as if every function inside wrote `-[!E]>`.
Reaching one is E0749 with the call chain. `jet new`
writes no authority row. A ceiling is something a team chooses to write; it
is not the price of running.

Jetpack records each dependency's inferred effect row in the lock: the first
build or run after `jet fetch` records it, and a refetch or update keeps it.
When an update or an edit widens a dependency's row, the next build or run
prints which package gained which effect, with the call path to it, and
records the wider row; a row only widens. `jet build --locked` refuses each
widened effect (E3513) at the function that performs it, with the same call
path, and writes no lock. A dependency's line under `authority: { grants: { … } }` is its whole
limit, in place of `allow`: `grants: { json: [], dice: [Rand] }` lets `dice`
use only `Rand` and `json` nothing, even when `allow` lists more. A `deny`
row wins over every line, as it wins over `allow`: no line lets a dependency
past a denial written above it (`Panic` is deny-only, so no
line grants it). A dependency that reaches an effect outside its limit or inside `deny` fails
the build with E1220, naming the dependency, the effect and the call path. A grant line is one the user writes; `jet add` writes
none. See
[`Examples/Modules/Packages/GrantLine`](../../Examples/Modules/Packages/GrantLine/package.jet).
An effect a dependency declares as its own root, a kind of no Prelude effect,
is governed by these rows like a Prelude root, under the name the manifest
gives it: `ledger.Ledger` for the `Ledger` effect of the dependency `ledger`.
`allow: [IO, ledger.Ledger]` admits it, a `grants` line names it the same
way, a `deny` row refuses it, and a kind of it is governed through it. A new
package effect needs no edit to the compiler's policy code. A dependency
effect that is a kind of a Prelude effect is governed through that effect.
Code run straight from a URL or the registry
is pinned by content hash and asks before its first run in a terminal; its
own `allow` rows acknowledge nothing. A yes is kept with the pinned bytes, and
changed bytes or new effects ask again. Without a terminal it stops before
running, and the Fix names the `-A` command.

Command-line authority uses one rights surface: `--allow <RIGHTS>` and
`--deny <RIGHTS>`, where the value is a comma-separated list of canonical roots
or leaves, such as `--allow FS.Read,Time`. The spaced form is also accepted.
`-A` (`--allow-all`) is `--allow` with every right; a deny still wins over it.
The CLI has no per-effect flag family: all authority uses this one rights
surface.

A file whose first line is a `#!/...` launch line, such as
`#!/usr/bin/env jet`, is a script. A script follows the same rules as any
program: it runs, prints the same notice when its effect set changes, and is
fully checked. A script is a standalone program wherever it lives, never a
member of the package around it. `jet <file> [args...]` runs a file, and every word after the
file is the program's, so an executable script runs as `./tool.jet args`.
Every run compiles the script again, even when it is unchanged; no built
program is kept between runs.

A path the user types on the command line grants reading that path. When a
program's `#CLI` entry has a `Path` input and the run's command line gives it
a value, by name (`--input notes.txt`) or by position (`wc.jet notes.txt`),
the path is designated: it resolves once, before the program starts,
following `..` and symbolic links, and the run may read exactly the file it
resolves to, or everything beneath a directory. A run whose reads are
confined (a scoped `FS.Read("<path>")` in `--allow` or in the package's
`authority.allow` row) may also read each designated path and nothing else
new; the host sandbox still refuses a sibling. A designation never grants
writing: a run whose writes are confined (`FS.Replace("<path>")`) is refused
a write of a designated path outside them. A value an environment variable or a default filled designates
nothing, a `String` input that holds a path designates nothing, a typed path
that names nothing designates nothing, and a `deny` still wins: `--deny
FS.Read` stops the run with E1803. The notice names the designated paths as
the command line typed them:

```text
note: wc.jet reads files; reading `notes.txt` is granted by argument (-A hides this)
```

and `jet run --verbose` adds one line for each, naming the path it resolved
to: `jet run: reading /work/notes.txt is granted by argument (--input notes.txt)`.

A run's temporary files live in a private folder of its own. The first
`core.files.temp_dir` or `temp_file` call of a run makes
`<temp>/jet-run-<pid>-<nanos>`, open only to the running user (mode `0700`
on Unix), and every later one places its folder or file inside it. The run
removes that folder and everything in it when it exits: after `run`
returns, and after a panic, a `process.exit` or an error stops the program,
so a failed run leaves nothing behind. Making the folder
needs no grant beyond the `FS` effect the call already names, and a `deny`
row still refuses it (`--deny FS` stops the run with E1803). A folder
the program keeps past its run comes from `mkdtemp` or `tmpdir`, which stay
in the host's temporary directory.

### Function and block ceilings

A function may omit an effect row; sema still infers its complete transitive
row. A declared row is an upper bound, not a claim that the function uses every
listed effect. The unannotated form uses `-> Type`; an effect ceiling is written
before the return type, as in:

```jet
load: fn(path: String) -[FS]> String {
    core.files.read(path)
}
```

The body must use a subset of the declared set. An omitted effect is E0740 and
names the introducing call and the declared set. `-[]>` is an empty upper bound;
any effect in the body is rejected as a purity violation. Effect annotations
are erased, so an annotated and an unannotated function with the same body
produce the same runtime code.

`#FX(...) { ... }` applies the same idea to one block:

```jet
use files: core.files

run: fn() {
    #FX(FS, IO) {
        text: files.read("x") !! panic("cannot read x")
        print(text)
    }
}
```

The region permits only the listed effects, including effects reached through a
call, or reports E0712. It is a ceiling, not a grant: the operations still
happen and contribute to the enclosing function's inferred row. A block whose
list has no scoped `FS` or `Net` entry disappears in generated code.

Written above a module, a struct or an enum, `#FX(...)` caps every function
inside it with the same list, including what each function reaches through a
call:

```jet
#FX(IO, !FS)
Report: struct {
    title: String,

    show: fn(self) { print(self.title) }
}
```

A type's cap binds the methods in its body, the trait impls written in it, and
`impl` blocks written apart from it. A module's cap binds every function in
the module, including the methods of the types declared in it and the default
bodies of its traits, which keep the cap in every impl that inherits them; a
generic module's cap binds the functions of every instance. Written above a
file's `use` lines, `#FX(...)` caps every function in the file. A plain entry
is a ceiling and a `!` entry is a denial; `#FX()` is the empty ceiling,
so every function under it is pure. Reaching outside a ceiling or a denial is
E0749 at the offending function, with the cap as the secondary label. A row
written inside a cap may only narrow it: a declared effect outside the ceiling,
or one the cap denies, is E0749 even when the body never uses it. A type's
cap also binds the lambdas written in its methods, the trait default bodies it
inherits, its `Close` impl, its function-typed fields and calls through its
trait-value fields. A function-typed field whose row reaches outside the cap
is E0755 at the field, and each method that calls it is E0749.
A declaration takes one cap: a second `#FX` marker on it or above it is
E0999. A type without
`#FX` keeps its inferred rows unchanged. A public type's, trait's or module's
cap is part of its package's published API: widening or removing it under a
non-major release is E1218, and narrowing or adding one is a minor change,
E2612 under a patch release.

An entry of a cap or a block is spelled as a row entry: a dotted effect, one
with a plain string scope (`FS.Read("data/")`, `Net("api.example.com")`), or
a bounded denial `!Mem.Alloc(above: N)` or `!Mem.Stack(above: N)`. Any other
argument is E0119, as is either without `!`. A scoped `FS` or `Net` entry is
mediated at run time as a written row's is (see "Effect scopes"): while a
capped function runs, its cap is in force before its own row, and while a
block runs, its list is in force, for every callee and every task it spawns.
So

```jet
#FX(FS.Read("data/"))
Reader: struct {
    read: fn(self, name: String) -> String { files.read("data/{name}") !! "refused" }
}
```

refuses `name` set to `../secret.txt` with E0740 at every optimization level.
A block inside a lambda, and a lambda that escapes its capped function, are
checked at build time only.

A type's inferred row is everything a value of it can reach: its methods'
solved rows, the rows written on its function-typed fields, and the inferred
rows of the types its fields and enum payloads hold, through lists, maps,
optionals, results, tuples and type arguments. The rows are solved to a fixed
point, so a recursive type, or a cycle of types that hold each other, settles
on the union of every member's own effects.

`jet explain effects <file>:<line>` prints every cap in force at a site,
nearest first: its `#FX` blocks and lambdas, the enclosing function's row, the
cap of the trait the method implements, the type rung, the module rungs (the
inline module caps, a generic module's cap on each function of its
instances, the file-head cap and the caps where the file's module is
declared), the
package `authority` rows, and `run`, each with the `file:line` that writes
it, then what the site reaches, deny-only effects such as `Panic` included,
and the call chain to each effect, every name as the source spells it.
`--caps` lists every file-head, module, type and trait cap under a path.

### Higher-order and trait effects

A higher-order function's written effect row covers its own work, while a
non-escaping rowless `fn` parameter that the helper only calls or forwards
passes its effects through to each caller automatically. A lambda is walked inline, so its effects are charged where
it is written. Calling a lambda written in the function's body, through a `:`
local bound to it, adds nothing more: a `-[IO]>` function may call a local
lambda that prints. A directly named function contributes its known row.

```jet
apply: fn(f: fn(Int) -[IO]> Int, x: Int) -[IO]> Int { f(x) }

log_it: fn(n: Int) -[IO]> Int {
    print(n)
    n
}

run: fn() -[IO]> {
    print(apply(log_it, 1))
}
```

If `log_it` reaches `Net`, the call in `run` violates the `IO` ceiling. A
function-typed parameter can carry its own bound, such as `fn(Int) -[Net]> Int`;
passing a callback outside that bound is E0747. The bound may name a library
effect (`fn() -[Assets]> Int`): a call through the parameter does what the
`#FX(…)` above `Assets` lists. Every enclosing `#FX(…)` / `#FX()` cap or
`-[!E]>` denial inside a helper still binds every pass-through callback it
invokes (E0712 / E0747). A callback parameter that escapes pass-through (stored,
reassigned, or captured) requires a written row under an enclosing ceiling
(E0743).

Struct function fields follow the same rule: a lambda inside a
struct literal is charged where written, and a non-escaping struct parameter
passes through the fields it calls so each caller pays only for the lambdas it
supplies. Once a struct value comes from storage or a function return, calling
a function field uses the field's written row, else the struct's `#FX(…)` cap;
with neither under an enclosing ceiling, E0743 reports the missing bound (with
a Safe auto-fix when the struct and every store to the field are local and
private).

A trait method may declare an upper bound:

```jet
Shape: trait {
    area: fn(self) -[]> Int,
}

impl Square.Shape {
    area: fn(self) -[]> Int { self.side * self.side }
}
```

Every implementation must fit the bound or E0742 is reported. An impl method
that writes no row takes the trait's bound as its ceiling, so
`area: fn(self) -> Int { … }` is pure here; this holds for the Prelude's
`DSL.parse` and `encode_hole` too.

Trait values follow the same pass-through and storage-bound rule without
whole-program implementer unions: a non-escaping trait-value
parameter passes through so each caller pays for the concrete type it boxes. A
trait value read from storage uses the trait method's declared row, else the
trait's `#FX(…)` cap; with neither under an enclosing ceiling, E0743 reports
the missing bound (with a Safe auto-fix only when the trait and all
implementations are local and private).

Written above a trait, `#FX(...)` (or `#FX()` for pure) caps every
implementation of the trait's methods, in any package, with the same list,
including what each reaches through a call. An `impl Trait` block written in a
struct's body and one written apart from the type are both bound. Reaching
outside the cap is E0754 at the offending method, with the cap as the secondary
label:

```jet
#FX(!FS)
Source: trait { text: fn(self) -> String }
```

A call through a type parameter (`<T: Worker>`) is resolved statically against
each concrete implementing type at each call site, so unrelated impure
implementers in other modules never pollute pure callers. Inside
`Traced: struct<T: Worker>`, `self.inner.work()` is not part of `Traced`'s
rows or its cap; `Traced<Loud>` does `Traced`'s work plus `Loud`'s, charged
where `Traced<Loud>` is written. A report there names the instantiation and
the implementation it runs.

### Opaque cryptographic values

`core.crypto` exposes opaque, move-only `Secret`, `SigningKey`,
`X25519SecretKey`, and `SharedSecret` values. They cannot be compared with
ordinary equality, cloned, hashed, printed, reflected, or serialized. Constant-
time operations are the comparison API. Raw bytes leave an opaque value only
through explicitly named expert exposure functions.

The expert surface names `xchacha20poly1305_seal/open`,
`aes256gcm_seal/open`, `ed25519_sign`, `ed25519_verify_strict`, `x25519_raw`,
`hkdf_sha256_raw`, `argon2id`, `secret_bytes`, `signing_key_bytes`,
`x25519_secret_bytes`, and `shared_secret_bytes`. Every expert call is
lexically inside `#Unsafe("reason")`; importing the module does not open that
gate. AEAD authentication failures use `CryptoError.OpenFailed`; X25519 rejects
an all-zero shared secret. HKDF output is at most 8160 bytes. Argon2id accepts
8192–262144 KiB, 1–10 iterations, 1–8 lanes, `memory >= 8 * lanes`, and
`memory * iterations <= 1048576`; salts are 8–64 bytes and output is 16–64
bytes. Invalid expert parameters use the `CryptoError` family.

A bound the compiler can see is checked at the call: an
argument outside one of the bounds above, or outside `hkdf_sha256`'s 0–8160-byte
length or `pbkdf2_hmac`'s 1–67108864-byte key length and at-least-one
iteration count, is E2702 (`Crypto API misuse`, with the operation, the bound
and the value), not a `CryptoError` at run time. The compiler sees a written
Int literal, and a byte argument's length when it is a list literal or a
fixed-length `[U8#N]` value; expert keys, secrets and public keys are 32
bytes, Ed25519 signatures 64, AES-GCM nonces 12 and XChaCha20 nonces 24.
E2702 is considered only once every other check passes: the argument's own
type error, an expert call's missing `#Unsafe` gate (E0510), an effect error,
or any other error is reported instead, and the call's own failure
propagation is not reported beside its E2702. A value only known at run time
still reaches the operation's own check.

`sealed.seal(recipients, source, destination)` and
`sealed.open(identity, source, destination)` (`core.files.sealed`) have unit success and the
explicit `FileCryptoError!` contract. The identity is read-borrowed rather than
moved. Both use the recipient-based JETC v2 envelope. The fixed prefix is `JETC`,
version 2, kind 1, suite 1, flags 0,
followed by little-endian header and body lengths. The authenticated header
contains a 16-byte file id, an ephemeral X25519 public key, a 16-byte nonce
prefix, a fixed 1 MiB chunk size, 1–256 canonical recipient stanzas, no
metadata, and its tag. Body records contain little-endian length, final flag,
ciphertext, and tag. Non-final records are exactly 1 MiB, and an exact multiple
has one empty final record. Readers bound declared sizes before allocation and
accept only safe-open v2.

Sealing snapshots and revalidates a no-follow regular source before requesting
randomness. Seal and open stream one authenticated chunk at a time, poll
cancellation between chunks, zeroize secret and plaintext buffers on every
exit, and publish with atomic no-overwrite semantics only after authentication
and durable staging. Safe-open identity, framing, recipient, and authentication
failures collapse to `FileCryptoError.OpenFailed`; no partial destination is
published. A target without the required native bridge fails closed rather than
claiming filesystem JETC support.

### HTTPS and graphics

`core.net.fetch` and `core.http.client` support `https://` through the rustls
bridge and system certificate roots. Plain `http://` remains available for
loopback and existing endpoints. Handshake, trust, and missing-root failures
are E4201, E4202, and E4203. Advanced client configuration belongs in
`core.net.tls`. HTTPS serving is an explicit labeled argument:
`Server.serve(addr, mux, tls: Server.tls(cert, key))`; an unlabeled TLS value is
rejected so the transport choice is visible at the call site.

`core.ui` windows draw through the `Frame` of each loop turn, rasterized in Jet
the same way on every backend.
`clear_background`, the 2D shapes (pixels, rectangles with outlines, gradients
and rounded corners, lines, circles, ellipses, rings and sectors, triangles and
regular polygons) and `draw_text` (anti-aliased Atkinson Hyperlegible Next at
any pixel size, whose width `measure_text` reports without an effect) paint a
premultiplied RGBA canvas the size of the window by core.ui's one blend rule,
source-over on the sRGB bytes (each byte becomes `s + (d * (255 - a) + 127) / 255`
for the premultiplied source byte `s`); the frame presents the
canvas when the next frame begins unless the program presented its own pixels.
`load_texture_atlas` decodes the atlas's PNG texture in Jet, and `draw_sprite`
blits a named region of it onto the canvas. The collision checks
(`check_collision_*` and `get_collision_rec`) are pure `Float` functions that
need no effect, as are the CPU image functions (`gen_image_*`,
`get_image_color` and `image_*`), which change an `Image` in place through `^`;
`window.load_image_from_screen()` copies the canvas. `core.game` is
scene-first: `game.Scene.new`, `scene.assets.image` and `sound`,
`scene.input.bind`, `scene.component<T>()`, `scene.query<T...>()`,
`game.Replay.record`, `game.Backend.headless`, and `game.run` provide
deterministic headless replay with a frame hook.

## Expert memory tier

The low-level tier keeps ordinary Jet free of raw pointer syntax. `use core.mem`
is the discovery gate for pointer types and operations; `#Unsafe("reason")`
is the audit gate. A low-level operation outside the corresponding gate is a
compile error, not an implicit authority escalation.

**S58 tier rule.** The two gates are S58, and one rule gives every `core.mem`
item its gate. An item is audit-gated exactly when using it makes a raw
pointer (from an address, from fresh storage, or as another type or position:
`from_addr`, `Ptr.from_addr`, `alloc_raw`, `Ptr.cast`, `Ptr.add`,
`Ptr.offset`, `Ptr.byte_offset`), makes a View over one (`window`), reads or
writes through one (`volatile_read`, `volatile_write`, `copy`, `fill`,
`list_append`, `list_copy`), or releases, hands over or re-accounts raw
storage (`free_raw`, `Region.adopt`, `mapped`, `unmapping`). Each of these
rests on a liveness, alignment, extent or ownership promise only its caller
can make. The operators `*x` and `p.*` fall under the same rule. Every other
item is import-gated: it owns its storage (`Arena`, `Bump`, `Pool`, `Fixed`,
`Region`, `Block`, `Atomic`), works only through checked places (`Pin`,
`pin`, `swap`, `replace`, `stream_store`), or is an inert name or value
(`Ptr`, `address_of`, `AllocError`, `CSize`, `Allocator`). The rule moves no item. It
has one named exception: `Atomic<T>` is also the prelude's lock-free state
holder, so it is reachable without the import. `CORE_MEM_GATE_TIERS` in
`Compiler/JetFoundation/Data/Syntax/CoreSurface.jet` is the one table. It tiers
every export, and every member whose tier differs from its type's. The
compiler build refuses an export with no tier, and
`Tests/Guards/CoreMemTiers/core_mem_tiers.jet` fails when the table and the
checker disagree.

### Pointer operations and lifetime sentries

`*x` takes a raw pointer to `x`, and `p.*` dereferences it. These operations
require `use core.mem` and an audited region. `mem.address_of(x)` produces an
inert address value and can be named outside the audit gate, but using that
address as a pointer still requires the gate. `mem.volatile_read(p)` and
`mem.volatile_write(p, value)` provide explicit typed volatile/MMIO access.
Under the memory sentry each is a checked raw access, as a read or write
through `p.*` is: a misaligned `p` is a located R0803 fault, a value past the
end of its live storage R0801, and one in released storage R0802, the same
for a pointer remade from an address with `Ptr.from_addr`. See
`Tests/Cases/MemoryKernel/a_raw_read_or_write_needs_a_live_aligned_value.case`.

A hardened build (the `hardened` profile, or `harden: true` in the package
policy) runs every sentry above and also watches the bytes `mem.alloc_raw`
gives until their release. A raw access to them that races another task's
access, one of the two a write, with no synchronization point between them
is a located R0805 fault. The synchronization points (a task spawn, start,
end or join, a channel send or receive, a `Shared` guard taken or given back,
a condition notify, or an atomic operation) fall in one order, and an access
is ordered after another task's access when that task passed a point after
its access that comes no later than the last point the accessing task
passed. A task runs under the `#Unsafe` gate in force where it was spawned.
A raw read of bytes no write has reached since the allocation is R0806; and
a raw write through any other pointer to bytes a statement still lends as a
`^` view (`bump(p.*)`) is R0807. `mem.free_raw` holds a released block back
from reuse until 256 later raw releases, so a second release through a stale
copy of the pointer is R0804 even after later allocations. A copy does not
check its source bytes as read, and a `mem.window` view's bytes and bytes a
foreign call receives count as written. Every foreign call is fenced: each
raw pointer argument is checked as a write over the extent its count
parameter names (one element when it has none) before the call, and the
report names the foreign component. Safe Jet code gets no added check, and a
plain release build carries none of these sentries. See
`Tests/Cases/Hardened/`.

`harden` and `contain` are the package guarantee dial. Only `package.jet`
sets them, and they only tighten:
`harden` takes only `true`, and `contain` only names dependencies. The entry
package's `harden` covers every dependency, and a dependency that writes
`harden: false` is a malformed manifest (E1215). `#Policy(harden)`,
`#Policy(contain)` and the package spelling written as a source policy are
E0355. See `Tests/Cases/CLIPartsInspect/harden_monotonic.case`.

An address into a current stack frame has a runtime sentry whose registration
expires when that Jet frame ends. The build profile alone decides whether the
sentries run: dev and hardened builds always run them, and a release build
leaves them out; no source or package policy turns them off. Heap, static,
and foreign storage retain their own ownership rules. Code generation lowers
an audited region to the native
unsafe block; it does not invent a safety proof. E3101 reports a low-level
operation outside `#Unsafe`, E3102 reports a missing `core.mem` discovery
import, E3103 reports an unsafe function call without an enclosing gate, and
E3112 requires a nonempty reason. The audited example is
[`Examples/LowLevel/LowLevel.jet`](../../Examples/LowLevel/LowLevel.jet).

A function marker `#Unsafe("reason") fn` makes the entire function body an
audited contract. Its caller must itself be inside an enclosing unsafe region.
The reason belongs to `#Unsafe`; there is no separate audit marker in the
contract.

### Unchecked blocks

`#Unchecked(bounds) { … }` drops the list bounds checks of the index reads and
writes its block writes. It is valid only inside an `#Unsafe("reason")` region
(E0454 outside one), and `bounds` is the one check it names (E0455 for any
other). The check is skipped on O1, O2 and `--release`; O0 and compile-time
evaluation keep it, so a debug run still stops on a bad index. The block covers
its own statements only: an index after it, or in a function or closure it
calls, keeps its check. A slice and `xs.get(i)` keep theirs too. Each block is
an audited `check_removal` gate: `jet inspect gates` lists it with its span,
and a package or organization `policy: { check_removal: .Forbid }` refuses it
(E3415). There is no build option that removes a check. See
[`Examples/Memory/UncheckedBoundsScope.jet`](../../Examples/Memory/UncheckedBoundsScope.jet).

### Unsafe obligations

The obligation policy adds evidence without weakening either gate. With no
policy or `.GateOnly`, the mandatory reason and gate rules remain. An
`.Obligations` policy requires operation-specific typed assertions immediately
after each low-level operation using the closed facts `valid_ptr`, `aligned`,
and `no_alias`, for example `assert valid_ptr, aligned`. `.PerSite` additionally
requires every gate to select `obligations: .Track` or `.Skip`; an organization
floor may reject `.Skip`.

CI or an administrator supplies the floor through
`JET_ORG_UNSAFE_POLICY=<path>`. Its package-policy shape is
`policy: { unsafe: .Obligations, impure: .GateOnly, nondeterministic: .GateOnly }`.
The path is retained as provenance, and an unreadable or malformed configured
file fails closed. `jet inspect gates --kind unsafe FILE` reports each gate,
operation, discharge state, and effective policy. Assertions erase in sema
before the shared IR
boundary. See
[`Examples/LowLevel/UnsafeObligations.jet`](../../Examples/LowLevel/UnsafeObligations.jet).

### One audited-gate law

Every deliberate gate uses the same organization → package → module →
function → block tightening ladder. The policy keys and the scopes each accepts
are returned by `policy_rules()` in
[`Policy.jet`](../../Compiler/JetFoundation/Source/Policy/Policy.jet) (derived
from `registration_marker_rules()`). `unsafe`,
`impure`, and `nondeterministic` have their own modes; every other key accepts
`.GateOnly` (the default) or
`.Forbid`. An organization's `.Forbid` cannot be widened by a package
`.GateOnly` or a command-line allowance. Refusal reports the gate kind, its
use site, and the owning policy file.

These keys are package/organization settings, not source settings:
`#Policy(lint_allow)` is E0355. Source writes the concrete gate instead. A
lint exemption is `#Allow(Jet.LintName, "why this lint does not apply")`,
naming the lint by its diagnostic name (`Jet.UnitScalarRewrap`); its
reason slot is optional, but omission emits `Jet.AllowReason` (L3103). It
covers its target: a statement, a function or method, a struct field, or a
whole struct or enum type with its fields and cases.
`#Allow(Jet.AllowReason)` cannot suppress that audit and is E0355. Reviewed
corpus exemptions keep reasons at these source sites, not in manifest rows.
`jet fix` rewrites a lowercase `#allow(lint_name, …)` to `#Allow`.

`jet inspect gates` reports every kind, including lint allowances and their
written reasons. Structure gates record deliberate suppressions such as
`_name`, not ordinary unused names for which `_name` is merely a suggested
fix. Durable trust grants, dependency grants and `.Force` pins are checked
before their writer publishes state; invocation choices are checked before
dispatch. An ordinary deliberate `jet update jet` is not a forced pin.
See [`Examples/ErrorsAndEffects/Effects/AuditedGateLadder.jet`](../../Examples/ErrorsAndEffects/Effects/AuditedGateLadder.jet).

Each `#build.host.os` or `#build.host.arch` read is a `host_facts` gate at the
reading expression: `jet inspect gates` lists it, and a package or
organization `policy: { host_facts: .Forbid }` refuses it with E3415 at its
line, so a package can keep its build from depending on the machine running
it. `jet build` of a package also records each read in
`.jet/build/receipt.json` (`host_reads`: the source, its line, the fact and
the value read) and adds `host:<fact>=<value>` to the reading source's check
node, so the receipt of a build on another machine names other keys.

### Explicit pointer casts

Jet has no compact cast-and-dereference operator. To reinterpret an address,
first construct `mem.Ptr<T>.from_addr(addr)`, then use postfix `p.*` in the same
audited region. The two operations make the cast and dereference obligations
separate. The Jai comparison is illustrated by
[`Examples/LowLevel/PointerCastDeref.jet`](../../Examples/LowLevel/PointerCastDeref.jet).

### Raw pointer tools

`mem.Ptr<T>`, spelled through an import of `core.mem`, names the same type
as `*T`. An optional pointer is spelled `mem.Ptr<T>?`, since Jet's one
optional spelling is a postfix `?` (the ballot's `?mem.Ptr<T>` names this
type; `*T?` is a pointer to a `T?`). It is one machine word. The null
address is its `None`, so `Val(mem.Ptr<T>.from_addr(0))` is `None`, and a
present pointer is never null. Matching `.Val(p)` hands back the pointer
itself, with no box to unwrap. See
`Tests/Cases/UnsafeAndRuntime/an_optional_raw_pointer_is_none_when_null.case`.

`p.offset(n)` is the pointer `n` elements of `T` past `p`, at `T`'s List
stride, and `p.byte_offset(n)` the pointer `n` bytes past it; `n` may be
negative, and either way the result is a `*T`. Both are E3101 outside
`#Unsafe`, since a step can leave the storage `p` names. A step is not checked
where it is made. Under the memory sentry, a read or write
through the stepped pointer is checked like any raw access, so a read that
runs past the end of a live local is a located R0801 fault. See
`Tests/Cases/MemoryKernel/a_raw_pointer_steps_by_elements_or_bytes.case`.

`p.cast<U>()` is the same address as `p`, typed as a `*U`. It takes one type
argument and no value arguments, and it is E3101 outside `#Unsafe`. A cast
moves no bytes and checks nothing where it is made. A read or write through
the `*U` is a raw access at `U`'s size and alignment, so under the memory
sentry a cast pointer that is not aligned for `U` is a located R0803 fault
where it is read. See
`Tests/Cases/MemoryKernel/a_raw_pointer_cast_reads_the_same_address.case`.

`mem.copy(to, from, count)` moves the bytes of `count` `T`s from `from` to
`to` as one memmove, so the two ranges may overlap and the result is as if
the bytes went through a buffer. The copy is bitwise: a `T` that owns a
resource is not cloned, and the places it lands on are not dropped first.
`mem.fill(to, value, count)` stores a copy of `value` in each of the `count`
places at `to`, without dropping what they held, and drops `value` after.
A `count` of zero or less touches nothing. Both are E3101 outside `#Unsafe`.
Under the memory sentry, each whole range (`count` times `T`'s List stride
bytes) is checked before any byte moves, so a range that runs past a live
local is a located R0801 fault. See
`Tests/Cases/MemoryKernel/a_raw_block_copy_and_fill_move_whole_ranges.case`.

`mem.list_append(values, from, count)` grows the List `values` by the
`count` `T`s at `from` and gives `true`; `mem.list_copy(to, values, start,
count)` moves `values[start..<start + count]` to the `count` `T`s at `to`.
Each is one memmove of the bytes, bitwise as `mem.copy` is. A full List's
buffer grows to twice its capacity, or to the new length when that is
more, and its elements move before the old buffer goes, so `from` may name
the List's own elements. `list_append` gives `false`, and leaves the List as
it was, when `count` is negative or the growth fails; a `count` of zero
appends nothing. A `list_copy` range that is not inside the List stops the
run as the slice `values[start..<start + count]` does. Both are E3101
outside `#Unsafe`, and under the memory sentry the whole raw range is
checked before any byte moves. See
`Tests/Cases/MemoryKernel/a_raw_list_append_and_copy_move_whole_ranges.case`.

`mem.alloc_raw(size, align)` takes a byte size and a byte alignment and gives
`mem.Ptr<U8>?`: `size` fresh, uncleared heap bytes at an `align` boundary, or
`None` when `size` is not above zero, `align` is not a power of two, or the
heap refuses. It is not generic; `p.cast<U>()` gives the typed view, and
`mem.copy` over the bytes is overlap-safe (a memmove). `mem.free_raw(p)`
releases the block. Its parameter takes the pointer (`^^mem.Ptr<U8>`), so the
binding is gone after the call and a second release of it is E0209. Both are
E3101 outside `#Unsafe`. Under the memory sentry the bytes are a live
allocation until their release and are quarantined after it, so a read
through a kept copy of the pointer is a located R0802 fault and a second
release through such a copy a located R0804 fault. See
`Tests/Cases/MemoryKernel/raw_heap_storage_is_taken_and_released.case`.

`mem.mapped(address, bytes)` and `mem.unmapping(address, bytes)` keep the
memory sentry's account of an OS mapping. `mapped` makes the whole pages over
`bytes` at `address` live storage, as `alloc_raw` does its block, so a checked
raw access into a fresh mapping passes. `unmapping`, called just before the
pages are unmapped, takes them out of the live storage without writing them,
so a checked access after the unmap is a located R0801 fault. An image
without the sentry builds neither call. Both are E3101 outside `#Unsafe`, and
only the kernel's mapping primitives may call them: `Region.reserve` and
`close`, and JetBackend's `os_map`, `os_map_with` and `os_unmap`
(`Source/OS/Linux.jet`). Any other caller, a kernel file or a single program
included, is E3113. The runtime's own mappings go through the same layer's
untracked forms, `os_map_untracked_i64`, `os_remap_untracked_i64` and
`os_unmap_untracked_i64`, which hold the one mmap, mremap and munmap call
and keep no account: the heap registers each block it hands out, a Region
its pages at reserve and a stack frame its own storage, and the rest (fault,
trace and receipt scratch, the Secret registry) is read by the runtime
alone. See
`Tests/Cases/MemoryKernel/a_mapping_is_live_storage_until_it_is_unmapped.case`.

`mem.window(owner, p, len)` gives a `View<T>` over the `len` `T`s at `p`,
tied to `owner` as a declared view is tied to its source (`-> View<T> from
owner`); a `len` below zero gives an empty View. It reads like any View:
`w.len()` is its length, `w[i]` reads element `i` and stops the run when `i`
is outside `0..<w.len()`, and `w.get(i)` is `None` there. An index the type
proves in bounds is a bare load. The View cannot be read after `owner` is
moved, consumed or closed (E0212), nor leave the scope that holds `owner`
(E2305), so a kernel names the handle that owns the memory and every View it
hands out ends with that handle. `mem.window` is E3101 outside `#Unsafe`,
while reading the View it gives is not. See
`Tests/Cases/MemoryKernel/a_raw_window_checks_each_index.case`.

### Allocator families

`core.mem` exposes `Arena`, `Bump`, `Pool`, and `Fixed`; constructing and using
these allocators does not require `#Unsafe`. `Arena`, `Bump`, and `Pool` are
ordinary `core.mem` declarations whose `new` reserves the runtime storage.
`Arena.new()` or `Arena.new(capacity: N)` grows aligned heterogeneous chunks;
`Bump` places monotonically in one caller-capacity buffer; `Pool` owns a
caller-bounded slot count and reuses compatible size/alignment classes after
reset. A negative capacity or slot count stops the program as an out-of-range
index does. A literal capacity is the bound `!Mem.Alloc(above: N)` checks
against. Values are dropped in reverse allocation order before storage is
reused. Each allocator type is declared `#Local`, so move plain owned data
across a task or channel rather than moving the allocator itself.

`arena.reset()` retains backing storage for reuse. Terminal release uses the
universal resource operation `close(allocator)`; `.free()` is not the
allocator release spelling. Using an allocator after its move is E0121. The
walkthrough is [`Examples/Memory/Allocation/Arena.jet`](../../Examples/Memory/Allocation/Arena.jet).

The fallible allocation family is separate from plain abort-on-failure calls:
`List.try_new`, `List.try_with_capacity`, `try_push`, `try_reserve`,
`Map.try_insert`, `String.try_push`, and each allocator's `try_alloc` return
`AllocError { requested_bytes, allocator }`. A plain `new`, `alloc`, or
mutation retains its abort-on-failure behavior. A plain `alloc` past a
`Pool`'s slots or a `Fixed` buffer's bytes stops the program as `panic` does
(`Jet.Panic`, exit 70), with a message naming the allocator and its bound, on
every tier and on web. Every optimization level
(`O0`, `O1`, and `O2`) carries the same fallible result; they do not choose a
different allocation policy. A value `try_alloc` accepts belongs to its
allocator as an `alloc` value does: it closes and drops once, at reset or
close, and the Result carrying its view owns none of it. `AllocError` is a
member of the Core error family, so a refused allocation propagates into the
default `Err` (in `run`, for example) without a declared conversion. The
Prelude's `impl Err.From(AllocError)` allocates nothing: its message is the
static text `memory allocation refused`. A handler that needs the requested
bytes handles the `AllocError` before it converts. A `Never!` function can't
propagate it (**E2404**). See
[`Examples/Memory/Allocation/TryAllocation.jet`](../../Examples/Memory/Allocation/TryAllocation.jet).

### Arena regions and scope-bound views

`arena.alloc(value)` places a value in retained arena storage and returns a
scope-bound view, not an owned copy. `reset()` mutably borrows the arena and
`close(arena)` consumes it, so the compiler rejects either operation while a
view is live. The runtime has one narrowly contained lifetime-extension helper
inside the memory implementation; that lifetime never appears in user syntax.

A view must stay inside its region and before the arena is reset or closed.
E0631 rejects a view returned, stored in another owner, passed to a `^` or `^^`
parameter, or captured by an escaping closure. E0632 rejects a read after the
arena reset. Regions are implicit and scope-inferred from the lexical scope of
the arena binding. Expert code may use `#Region(r) { ... }` for a named or
narrower region, or one spanning more than one allocator; the same escape rule
applies. Views are non-reassignable, non-escaping locals, and analysis that
cannot prove those properties is rejected. The example and diagnostics are
[`Examples/Memory/Allocation/ArenaRegions.jet`](../../Examples/Memory/Allocation/ArenaRegions.jet),
[`Tests/UI/arena_view_escape.stderr`](../../Tests/UI/arena_view_escape.stderr),
and [`Tests/UI/arena_view_after_reset.stderr`](../../Tests/UI/arena_view_after_reset.stderr).

### Memory, pointer, sentry, context, and cycle status

What builds and passes goldens on `O0`, `O1`, and `O2` today, and what remains
unbuilt:

- **Arenas (`Arena`, `Bump`, `Pool`, `Fixed`, `try_alloc`, scope-bound views)**:
  built and proven by
  [`Examples/Memory/Allocation/Arena.jet`](../../Examples/Memory/Allocation/Arena.jet),
  [`Examples/Memory/Allocation/ArenaRegions.jet`](../../Examples/Memory/Allocation/ArenaRegions.jet),
  [`Examples/Memory/Allocation/FixedBacking.jet`](../../Examples/Memory/Allocation/FixedBacking.jet),
  [`Examples/Memory/Allocation/TryAllocation.jet`](../../Examples/Memory/Allocation/TryAllocation.jet),
  [`Examples/Memory/Allocation/UserAllocator.jet`](../../Examples/Memory/Allocation/UserAllocator.jet),
  [`Examples/Memory/Allocation/ProgramAllocator/run.jet`](../../Examples/Memory/Allocation/ProgramAllocator/run.jet),
  and [`Examples/Memory/Allocation/PoolStaleID.jet`](../../Examples/Memory/Allocation/PoolStaleID.jet).
- **Raw pointers (`mem.Ptr<T>`)**: built and proven by
  [`Examples/LowLevel/PointerCastDeref.jet`](../../Examples/LowLevel/PointerCastDeref.jet),
  [`Examples/Memory/Unsafe/UnsafeSentries.jet`](../../Examples/Memory/Unsafe/UnsafeSentries.jet),
  and [`Examples/Memory/Unsafe/UnsafeSentriesProvenance.jet`](../../Examples/Memory/Unsafe/UnsafeSentriesProvenance.jet).
- **Lifetime sentries**: built and proven by
  [`Examples/Memory/Unsafe/UnsafeSentries.jet`](../../Examples/Memory/Unsafe/UnsafeSentries.jet)
  and [`Examples/Memory/Unsafe/UnsafeSentriesProvenance.jet`](../../Examples/Memory/Unsafe/UnsafeSentriesProvenance.jet).
- **`#Context`**: `#Context(allocator:)`, `context.allocator`, `#ContextKey` /
  `context.get`, `context.logger`, `context.print`, `context.interaction`, `context.on_stop`,
  `context.trace`, `context.deadline`, `context.thread`, and spawned-task
  inheritance are built and proven by
  [`Examples/Memory/Allocation/ContextAllocator.jet`](../../Examples/Memory/Allocation/ContextAllocator.jet),
  [`Examples/Memory/Allocation/ContextAllocatorRead.jet`](../../Examples/Memory/Allocation/ContextAllocatorRead.jet),
  [`Examples/Concurrency/Context/ReadFields.jet`](../../Examples/Concurrency/Context/ReadFields.jet),
  [`Examples/Concurrency/Context/ScratchBlock.jet`](../../Examples/Concurrency/Context/ScratchBlock.jet),
  [`Examples/Concurrency/Context/TypedKeys.jet`](../../Examples/Concurrency/Context/TypedKeys.jet),
  [`Examples/Concurrency/ContextLogger.jet`](../../Examples/Concurrency/ContextLogger.jet),
  [`Examples/Concurrency/ContextPrintStyle.jet`](../../Examples/Concurrency/ContextPrintStyle.jet),
  [`Examples/Systems/Terminal/InteractionProvider.jet`](../../Examples/Systems/Terminal/InteractionProvider.jet),
  [`Examples/Concurrency/ContextOnStop.jet`](../../Examples/Concurrency/ContextOnStop.jet),
  [`Examples/Concurrency/Context/Trace.jet`](../../Examples/Concurrency/Context/Trace.jet),
  [`Examples/Concurrency/ContextReads.jet`](../../Examples/Concurrency/ContextReads.jet),
  and [`Examples/Concurrency/ContextTaskInherit.jet`](../../Examples/Concurrency/ContextTaskInherit.jet).
- **Cycles**: Jet has no tracing collector. A write that can close a strong
  `Shared` cycle is rejected (E0221); intentional cycles use `Shared.Weak`
  back-edges, built and proven by
  [`Examples/Memory/Shared/SharedWeakCycle.jet`](../../Examples/Memory/Shared/SharedWeakCycle.jet).
- **Memory ledger**: `jet audit memory` reads exercised unsafe-sentry ledgers.
- **Unbounded stores**: The no-leak promise covers memory nothing can reach;
  data a live global, cache, or task still reaches is the program's own.
  `jet audit retention [--json] [<entry.jet>]` (also
  `jet inspect audit retention [--json] [<entry.jet>]`) lists every store of
  the checked program that can grow without a bound, as
  `<path>:<line>:<col>  kind=<memo|global|loop>  name=<name>  type=<type>`
  rows after an `unbounded stores: N` count: each `#Memo(bound: none)` cache,
  each module `Shared{…}` holder or storage binding whose type holds a
  String, list, map or unbounded Core collection at any depth, and each
  `loop` that no `break` leaves and no `return` ends while it appends to a
  collection declared outside it, marked `may grow` (`exact: false` in the
  `audit.retention` JSON) because whether it runs forever is undecidable.

## Defined behavior

A Jet program has no undefined behavior. Each safe operation below has one
result, the same on O0, O1, O2 and `--release` and on every platform: a
value, a stop with a registered report and exit status 70, or a refusal
while compiling. Raw-pointer sentries inside `#Unsafe` run in dev and hardened
builds (`--profile hardened`), while a plain release build leaves `#Unsafe`
sentries out. Outside `#Unsafe`, no build option removes a check. The one
place safe indexing gives up its bounds check is inside an `#Unchecked(bounds)`
block, which is valid only inside `#Unsafe("reason")` (see [Unchecked
blocks](#unchecked-blocks)): on O1 and O2 that index is not checked, so an
index outside the list reads or writes memory the list does not own. Foreign
code reached through `#Unsafe` is outside the promise, since Jet cannot check
what it does. Each row links the case that runs it on O0, O1 and O2.

| Operation | Result | Case |
|---|---|---|
| `Int` `+`, `-`, `*` past the one-word edges | The exact value: `Int` has no fixed width, so `Int.MAX + 1` is 9223372036854775808, while compiling too | [`int_never_overflows`](../../Tests/Cases/DefinedBehavior/int_never_overflows.case) |
| `-Int.MIN`, `Int.MIN.abs()` | 9223372036854775808 | [`int_min_negation`](../../Tests/Cases/DefinedBehavior/int_min_negation.case) |
| `Int.MIN / -1`, `/% -1`, `% -1`, `%% -1` | 9223372036854775808, 9223372036854775808, 0 and 0 | [`int_min_division`](../../Tests/Cases/DefinedBehavior/int_min_division.case) |
| `<<` on `Int` | Multiplies by a power of two: `1 << 64` is 18446744073709551616 | [`int_shift_left`](../../Tests/Cases/DefinedBehavior/int_shift_left.case) |
| `>>` on `Int` | Divides by a power of two, rounding down: `-8 >> 70` is -1, `8 >> 70` is 0 | [`int_shift_right`](../../Tests/Cases/DefinedBehavior/int_shift_right.case) |
| A negative shift count | Stops: `Invalid shift count` | [`negative_shift_count`](../../Tests/Cases/DefinedBehavior/negative_shift_count.case) |
| Fixed-width `+`, `-`, `*` past the type's range | Stops (`This addition overflows the value's type`), in release builds too | [`fixed_width_overflow`](../../Tests/Cases/DefinedBehavior/fixed_width_overflow.case) |
| A conversion to a fixed width that can't hold the value (`U8{300}`, `U8{U16{300}}`) | Stops: `Value doesn't fit in destination type` | [`fixed_width_narrowing`](../../Tests/Cases/DefinedBehavior/fixed_width_narrowing.case) |
| `I32{-2147483648} / I32{-1}` | Stops: the quotient overflows the type | [`fixed_width_division_overflow`](../../Tests/Cases/DefinedBehavior/fixed_width_division_overflow.case) |
| `wrapping(…)`, `saturating(…)`, `checked(…)` around a fixed-width operation | The wrapped value, the nearest bound, or `None` | [`fixed_width_overflow_words`](../../Tests/Cases/DefinedBehavior/fixed_width_overflow_words.case) |
| A fixed-width shift by its width or more (`U8 << 9`) | Stops: `shifting left by 9 bits is out of range` | [`fixed_width_shift_range`](../../Tests/Cases/DefinedBehavior/fixed_width_shift_range.case) |
| Division or remainder by zero | Stops: `divided by zero` | [`division_by_zero`](../../Tests/Cases/DefinedBehavior/division_by_zero.case) |
| `/` on two `Int`s | The exact quotient: `-7 / 2` is -3.5, `1 / 3` is 1/3 | [`int_exact_division`](../../Tests/Cases/DefinedBehavior/int_exact_division.case) |
| `/%`, `%` and `%%` on `Int` | `/%` and `%` are floored (`-7 /% 2` is -4, `-7 % 2` is 1); `%%` takes the dividend's sign (`-7 %% 2` is -1) | [`int_floored_division`](../../Tests/Cases/DefinedBehavior/int_floored_division.case) |
| `/` and `%%` on a fixed width | Truncated toward zero: `I32` `-7 / 2` is -3, `-7 %% 2` is -1 | [`fixed_width_truncated_division`](../../Tests/Cases/DefinedBehavior/fixed_width_truncated_division.case) |
| `Float` division by zero, `0.0 / 0.0`, `-0.0` | IEEE 754: `inf`, `-inf`, `NaN`; `NaN == NaN` is false; `0.0 == -0.0` is true | [`float_ieee_specials`](../../Tests/Cases/DefinedBehavior/float_ieee_specials.case) |
| Printing a `Float` | The shortest text that reads back to the same bits: `0.30000000000000004`, `1e21`, `5e-324` | [`float_shortest_print`](../../Tests/Cases/DefinedBehavior/float_shortest_print.case) |
| A multiply then an add or subtract on `Float` | Each rounds on its own; only a written `math.fma` fuses them | [`float_never_fused`](../../Tests/Cases/DefinedBehavior/float_never_fused.case) |
| `xs.sum()` on `[Float]` | One fixed eight-lane addition order on every build | [`float_sum_fixed_order`](../../Tests/Cases/DefinedBehavior/float_sum_fixed_order.case) |
| `Float` to `Int` | A whole, finite value in range converts exactly; any other stops, and `checked` gives `None` | [`float_to_int`](../../Tests/Cases/DefinedBehavior/float_to_int.case) |
| `core.math` elementary functions (`sin`, `cos`, `exp`, `ln`, …) | The correctly rounded result, so the same bits on every platform | [`math_correctly_rounded`](../../Tests/Cases/DefinedBehavior/math_correctly_rounded.case) |
| A list index out of range, outside `#Unchecked` | Stops: `the list has 3 items, so position 5 doesn't exist`; `xs.get(i)` gives `None` | [`list_index_range`](../../Tests/Cases/DefinedBehavior/list_index_range.case) |
| A slice past the list's end | Stops: `can't slice 3 items from 1 to 9` | [`slice_range`](../../Tests/Cases/DefinedBehavior/slice_range.case) |
| Recursion deeper than the stack | Stops: `Stack overflow in` the function; where depends on the machine unless `#MaxDepth(n)` is written | [`deep_recursion`](../../Tests/Cases/DefinedBehavior/deep_recursion.case) |
| Argument evaluation | Left to right | [`argument_order`](../../Tests/Cases/DefinedBehavior/argument_order.case) |
| Map iteration | Yields entries in ascending key order, regardless of insertion order | [`map_iteration`](../../Tests/Cases/DefinedBehavior/map_iteration.case) |
| A read that may come before the first write | Refused while compiling (E0420) | [`uninit_read`](../../Tests/Cases/DefinedBehavior/uninit_read.case) |
| Tasks that could change one local at the same time | Refused while compiling (E0234); shared state goes through `Shared<T>` | [`task_shared_write`](../../Tests/Cases/DefinedBehavior/task_shared_write.case) |
| `String` length and positions | Count characters: `"héllo".len()` is 5 and `s[1..<2]` is `é` | [`string_characters`](../../Tests/Cases/DefinedBehavior/string_characters.case) |
| A `String` slice past the text's end | Stops at the Jet call site: `can't slice 5 characters from 1 to 9 (exclusive)` | [`string_slice_range`](../../Tests/Cases/DefinedBehavior/string_slice_range.case) |
| A raw access outside every live allocation (`#Unsafe`) | Faults: R0801, in dev and hardened builds (`--profile hardened`); a release build leaves `#Unsafe` sentries out | [`raw_outside_allocation`](../../Tests/Cases/DefinedBehavior/raw_outside_allocation.case) |
| A misaligned raw access (`#Unsafe`) | Faults: R0803 (`Jet.MisalignedRawAccess`), in dev and hardened builds (`--profile hardened`); a release build leaves `#Unsafe` sentries out | [`raw_misaligned`](../../Tests/Cases/DefinedBehavior/raw_misaligned.case) |
| A raw access after its storage's lifetime ended (`#Unsafe`) | Faults: R0802, in dev and hardened builds (`--profile hardened`); a release build leaves `#Unsafe` sentries out | [`raw_after_lifetime`](../../Tests/Cases/DefinedBehavior/raw_after_lifetime.case) |

## Imports and visibility

### Importing files, modules, and packages

Jet has two import forms: a quoted path names a file, and an unquoted name
names a module.

```jet
use {
    "scoring"
    text: util
    core.files
}
```

A quoted path is relative to the directory of the file containing the `use`.
The `.jet` suffix is implicit. A path cannot escape its project with `..`.
The last path segment supplies the default namespace; `alias: path` gives
either form an explicit alias.

Two or more imports are written as one `use { … }` block with one row per
line. A row is any import: a module path, `path#version`, a member
list `path.[a, b]`, a quoted file, each optionally after `alias:`. A file may
hold several blocks, and an inline module body takes its own. `jet fmt` writes
a lone import on one line and two or more as a block. A `use` row binds its
names only in its own scope; a module re-exports a name by declaring it as a
bare path, `clamp: core.math.clamp`, which `jet fmt` keeps right after the
imports.

```jet
use {
    "scoring"
    text: util
    core.files
    biggest: numeric.max
    core.math.[min]
}
```

`alias: path` binds `alias` to whatever `path` names. A path that names a
module (a Core, local, package or foreign language module) is that module
import. A path `owner.name` that names no module, under an owner that declares
the member `name` (a Core module, an inline or local module, the file a
body-less `owner: module` declares, a file import's alias, or a package
dependency), binds that member; any other path keeps its module error. A
member list names its members unrenamed: a renamed member is its own
`alias: owner.name` row. A row takes one alias, so `alias:` with a member
list is an error, and an empty block is an error.

An unquoted module name is resolved by recursively searching from the project
root for `name.jet` and for `name/run.jet`; `core` is a compiler-provided
namespace.
A realized `library` package is another module-search root, so its public
items are used with the same `use package;` and `package.item` syntax. The
package must already be realized: compilation does not realize dependencies on
demand. An `executable` package belongs on `PATH`, not in `use`; naming one in an
import is an error. If a package omits `kind`, its staged `bin/` output or top-level
`run` function makes it an executable; otherwise it is a library. An explicit
kind takes precedence. A single-file `jet run` or `jet build` still requires
an executable entry point and reports **E0101** when it has no `run` function.

A dependency package is checked as its own package. When the dependency has
errors, the importer reports them inline, followed by one **E0626** naming the
dependency and the `jet check` that checks it on its own; the dependency's
warnings stay with its own check. A path dependency declared by a dependency
must stay below that dependency's directory (**E1223**) unless the root
package declares the same directory itself, or reaches its sibling directory
through an explicit out-of-tree path dependency. This lets sibling packages such as
`Compiler/JetLexer` and `Compiler/JetFoundation` share a dependency. The host reads only the declared, reachable path-dependency
closure; opening that closure never fetches a source or contacts the network.
The UI fixture is
`Tests/UI/DependencyPackageErrors/`.

A package is one namespace. A package is a directory with a
`package.jet`, holding every `.jet` file below it except the files of nested
packages, or a single file that begins with a `package: { }` header. Its
files see each other's top-level names without any
import; a file of a package that imports another file by path is **E0623**,
and a top-level name declared in two files of one package is **E0624**.
Only loose files, which have no header and no `package.jet` above them,
import files by relative path. Files of one package may refer to each other
in a cycle; packages themselves are acyclic, and one package uses another
with `use package.[names]`, which reaches every name of the dependency outside its `priv` and `priv(package)` modules, in
any of its files. An executable package has one `run: fn`, except that each
file an `outputs:` entry names keeps its own `run: fn`; a
library package has none (**E0625**). An `outputs:` entry `file.callable`
names the member file whose stem is `file`, at any depth, and a callable it
declares. The UI fixtures are `Tests/UI/PackageFileImport/`,
`package_duplicate_name/`, and `library_package_run/`.
Library helpers consumed as `package.helper(...)` are declared at package
scope. Wrapping those helpers in an inline module adds another namespace; a
library output name does not flatten that module's members.

An explicit local import alias selects its bound module, even when a public
Core module has the same short name. Struct and enum identity comes from the
declaring module, not the leaf spelling: two modules' `Limits` records retain
their own fields and are different types, even if their field shapes agree.

Cross-file access is qualified:

```jet
score: scoring.score(91);
```

Every declaration and struct field is public by default and crosses a file
boundary. Privacy belongs to a `priv module`, whose
contents only its enclosing module uses, and to a `priv` struct field, which
only its type's module reads and writes.

```jet
greet: fn() -> String {
    "hello"
}

secret: fn() -> Int {
    42
}
```

The import graph is loaded before semantic checking, so checks cover the whole
program. The relevant diagnostics are **E0602** (path escapes the project),
**E0603** (missing import), **E0604** (import cycle), **E0605** (private item),
and **E0606** (ambiguous module). The executable import example is
`Examples/Modules/Imports/`; the corresponding UI fixtures are under
`Tests/UI/ImportEscape/`, `import_missing/`, `import_cycle/`,
`import_private/`, `import_private_field/`, and `import_ambiguous/`.

### Code modules

Code modules use `module` where Rust uses `mod`, and `.` where Rust uses `::`. The path-import form above remains the short form for importing one
file.

```jet
math: module {
    clamp: fn(value: Int, low: Int, high: Int) -> Int {
        if value < low { return low }
        if value > high { return high }
        value
    }
}

run: fn() {
    print(math.clamp(3, 0, 2))
}
```

`math: module` declares a file module. The loader searches beside the file for
`math.jet`, then for `math/module.jet`. Neither file is **E0607**; finding both
is **E0606**. `math: module { ... }` is inline and adds the `math` namespace to
the containing file; it performs no file lookup. A struct declared in an inline
module prints by its own name: `geo.Point{x: 1, y: 2}` prints `Point { x: 1, y: 2 }`.

Qualified access always works. `use math.clamp` imports one member, and
`use math.[clamp, lerp]` imports a member group. The `.[ ]` member-list form
has the same meaning after `use` and in an expression such as
`point.[x, y]`; use entries may also have aliases and dotted paths. Wildcard
imports are rejected with **E0612**. An unqualified import of an undefined
member is **E0611**, and importing an item from a module that is not in scope is
**E0610**.

Declarations are public by default. `priv`
is the only hiding form: a `priv` declaration at the top level of a package is
usable by every file of that package, and inside a module by that module and
its children (`priv(package)` there widens it to the package). `priv name:
module` keeps a module's contents to its enclosing module, and `priv(package)
module name` keeps them inside the package; a `priv` struct field is usable
only by its type's module. `priv(toolchain) name: module` is the Jet
toolchain's own: Core and the packages of the Jet distribution that supplied
Core declare it on a top-level file module, which only Core and those packages
reach. A package is one of them when its source root is one of that
distribution tree's own packages, the same test a `toolchain:` comptime input
passes; package names play no part. Reaching a private
declaration, module or field from outside reports **E0605** (for a
`priv(toolchain)` module, "`core.files.toolchain` is private to the Jet
toolchain"), importing a member of a private module **E0609**. Completion and
the generated reference never list a `priv(toolchain)` module. The private
native tools, `core.mem.native`, also admit an outside package that the
native provider registry in the Jet compiler's source names at the exact
content hash the project's lock records for it; any other use is **E0605**
("private native tools are only available to admitted providers"), which
names the registry, the owners' admission route, a revoked hash, and the
hash the registry admits instead.
A Core item named `__…` belongs to Core and the code the compiler generates,
and is `priv`; a public one is **E0645**. Core keeps each area's runtime
units (`Core/<Area>/Runtime/`) with the same rule: the area's source declares
`priv(package) runtime: module`, so a program outside Core that imports
`core.<area>.runtime.…` gets **E0609**.
These markers are errors whose fix deletes them: an unknown `priv(...)`
qualifier, `priv(package)` on a top-level declaration other than a module, and
`priv(toolchain)` outside the toolchain, where only `priv(package)` exists, or
on anything but a top-level file module (**E0414**), section labels
(**E0415**) and `priv(package)` on a field (**E0417**). Inline-module bodies
are type-checked in their defining scope, so siblings call each other freely.

A member import names any top-level declaration: a function, type, enum,
trait, tag, or constant. A constant is declared like any other item,
`MAX_ITEMS: 8`, and is read qualified (`limits.MAX_ITEMS`) or by name after
`use limits.[MAX_ITEMS]`. A `use` inside an inline-module body follows the
same rule.

A module is a value: its `core.meta` `Module` record. `m: text` binds the
`Module` of `text` and `show(lib.inner)` passes that of `lib.inner`. The
compiler fills `name`, `file` (from the package root), `doc` (the `///`
comment at the top of `module.jet`, or above an inline module) and `package`
(its package's `Package`). A module body may open with field lines that set
the rest, `maturity`, `category` and `deprecated`, before any binding:
`category: "billing"`. A field line is checked against its field's type, and
one that sets a compiler-filled field reports **E0111**. `pricing.category`
reads a field, and a module argument to a generic module, as in
`billing<pricing>`, reads as that module's `Module` in the instance. A Core
module is a value the same way: `m: math` after `use core.math` binds the
`Module` of `math`, whose `file` is its Core path (`core/math`, never a host
path), whose `doc` is the `///` comment its source opens with, and whose
`package` is named `core`; `text.wrap` names a Core module through its parent
likewise. A function the module offers is a value:
`f: text.shout` is the function, as `shout` is after `use text.shout`.

A type name is a value only where a `Type` is expected. The compiler's `Type`
is a type as a value: a `Type` parameter, field or result, a `[Type:V]` key, a
`[Type]` element, or the right of `==` against a `Type` takes a type name, so
`counts[Position] = 2` keys a map by type and `if t == { Position -> … }`
switches on one. `Type{Rock}` names one explicitly, and `type_of(p)` is the
static type of a name or field path, read without evaluating it. Two `Type`
values are equal exactly when they name one type, by its definition, its
module and its generic arguments: `Box<Int>` and `Box<String>` are different
keys, and two `Item` structs of two modules are two types. A type named
through its module is one as a bare name is: `Type{geo.Point}`,
`counts[geo.Point] = 1` and `t == geo.Point` name the `Point` of module `geo`,
inline or a file, and inside `geo` the bare `Point` names it too. A builtin
type's name is one as a declared type's is: `counts[Int] = 1` keys a map by
`Int`, and `type_of(n) == Int` holds for an `Int` binding. Inside a generic
body a type parameter is one too: `Type{V}`, or `V` where a `Type` is
expected, names the type each instance fills `V` with, and is equal to that
type's written `Type{…}`; `Type{Box<V>}` is `Type{Box<Int>}` at `V = Int`. A
`Type` displays its path, each declared type qualified by its module, and
only the compiler builds one. Two files of one name in two directories, such
as `a/shapes.jet` and `b/shapes.jet`, are two modules of one name. A type
that both declare under one path is qualified by its file's path instead
(`a.shapes.Point`), and by its package's name too when the files are in two
packages.

A running program holds a `Type` as one opaque word: it compares, hashes,
keys a map and displays its path, and no word is promised to be the same in
another process or build. Its members `identity`, `name`, `signature`,
`generic_bindings`, `kind` and `field_names` are compile-time facts: compile-time
code (`#run`, a marker, a DSL's `accepts`) reads them, and a read the running
program reaches from `run`, `main` or an exported function, directly or
through what they call or take as values, reports **E0956**. Its members
`fields` and `variants` list the type's fields as `[FieldInfo]` and its enum
variants as `[CaseInfo]`, the rows `T.reflect().fields` and
`T.reflect().cases` hold (empty when the type has none). They are
compile-time facts too, read only in code that runs while compiling (a
`#run` value, local or block, a module value): any other read, such as one
in a function body, reports **E0956**, and run-time code reads
`T.reflect().fields` instead.
The compiler reads them from the declaration, so they need a `Type` it knows
at the read (`Type{Point}.fields`, a type name, a constant), and one it
doesn't, such as a `t: Type` parameter, reports **E0956**. A program keeps
the paths of its types only when it displays a `Type`. `T.reflect()` stays
the run-time reflection call.

Anywhere else a type is not a value: binding, passing or printing a type, such
as `t: Rock` or `print(Rock)`, reports **E0636**. Build a value of the type,
write `Type{Rock}` for the type itself, or read a compile-time fact of it such
as `Rock.reflect().fields`.

A field of a struct is a value only where a `KeyPath` is expected. The
prelude's `KeyPath<T, V>` names a stored field chain of `T` whose leaf has type
`V`. Where a `KeyPath<T, V>` is expected (a parameter, binding, struct field,
return type, or explicit `KeyPath<T, V>{.address.city}` literal), a
leading-dot chain of stored struct fields or enum shared fields (`.title`,
`.address.city`, `.at`) is checked at compile time against `T`, visible where
the dot is written, and settles `V` as the leaf field's type. When `T` is a
type parameter of the called function, another argument settles it first,
also through a generic type: `typed_set(^form, .name, "Ada")` with
`form: ^WebFormTyped<Model>` checks `.name` against the form's model. A
library reads the dotted path with `path.name()`, so `form.validate(.carrier,
on: .Blur, with: check)` names `ShipForm`'s `carrier` field and `FieldChecks.check(…,
at: .ship_to.country, …)` locates a nested validation error. A name `T`
doesn't declare reports **E0302** at the selector and suggests the nearest of
`T`'s fields; a computed field, a call (`.carrier()`), an upper-case selector
(`.Carrier`) and a root with no stored fields (a type parameter, `Int`) report
**E0302** too. A private field outside its module reports **E0605**. Inside a
loop with no binding a bare `.name` reads the loop's item first, so there a
selector where a `KeyPath` is expected reports **E-SUBJECT-CALL**; name the
loop's binding (`loop ship in ships`). A `KeyPath<T, V>` supports `.name()`,
`.segments()`, `.get(root)`, `.set(^root, value)`, `.modify(^root, f)`,
composition via `.then(next)`, `Equatable`, `Display`, and direct bracket
indexing (`root[path]`, `root[.address.city]`, `root[path] = value`, and
compound `root[path] += delta` on mutable bindings). Only the compiler builds a
`KeyPath`: no text becomes one, and direct struct literals naming its private
fields report **E0605**. See
[`KeyPaths.jet`](../../Examples/Types/KeyPaths.jet).

An `impl` head that names a declaration through a module alias binds the alias
to the segment after it: `impl types.Span { ... }` extends `types.Span`, and
`impl Local.types.Named { ... }` implements `types.Named` for `Local`.

A directory module exposes a child only through an explicit re-export, a
bare-path declaration:

```jet
wrap: wrap.wrap
```

A public declaration that is not re-exported does not become part of the
parent directory's surface, and neither does the child module itself: when
`text/module.jet` re-exports only `shout: wrap.wrap`, reaching the file
from outside, as `text.wrap.wrap("hi")`, reports **E0605**.

A file and the item it re-exports may share a name, as `wrap` does above. The
re-exported item then owns the name in the parent:
`text.wrap("hi")` calls the function, and inside `text/module.jet` the plain
name `wrap` is the function too. The file is still reached where a module is
expected, at the start of a `use` path such as `use wrap.decorate`. Any other
`wrap.member` in the parent reports **E0628**, whose fix brings the member in
with its own `use` line. This holds for `use` rows and re-exports alike; every other
pair of equal names stays **E0105**.

Re-exported calls retain the defining function's borrow and move rules.
Examples covering file modules, inline modules,
qualified and grouped imports, and re-exports are in
`Examples/Modules/`.

### Generic modules

A generic module is a module template with type parameters and compile-time
value parameters. Applying it creates a specialized ordinary module.

```jet
cache: module<K: Hash, capacity: Int> {
    key_of: fn(k: K) -> String {
        "key"
    }
}

int_cache: cache<Int, 64>
```

Type and value parameters share the one angle list, and what follows `:`
determines each parameter's kind regardless of casing. An unannotated name
(`K`) is a type or module parameter with no bound; a module argument such as
`billing<pricing>` fills one too. An annotation naming a declared trait or
trait bound list (`K: Hash`, `k: [Hash, Eq]`) is a bounded type or module
parameter. An annotation naming a Tier-0 value type (`Bool`, `Int`, `Char`,
`String`, or a fieldless enum, such as `capacity: Int` or `N: Int`) is a
build-time value parameter. Any other annotation (`Float`, `[Int]`, a
non-trait struct, or an unknown name) is **E0856**. An instance gives its
arguments in the same order in its own angle list, `cache<Int, 64>`; a
comparison inside an argument is parenthesized, `keyed<(1 < 2)>`, so its `>`
closes nothing. A value argument must be an immutable Tier-0 comptime `Bool`,
`Int`, `Char`, `String`, or fieldless-enum value. The compiler closes and normalizes each argument before
specialization. Registered build facts may be leaves in such an expression and
use the same fuel-limited evaluator as other Tier-0 values. An `Int` value
parameter may also supply the generic-module fixed-list layout form
`[T#capacity]`. A value type mismatch is **E0853**.

The body has ordinary-module parity: it may contain functions, structs, enums,
tags, module-global values, traits and impls, tests and benches, nested modules,
generic modules, aliases, and other legal markers. Definition-site lexical
scope and all ordinary visibility rules remain in force.

An instance is identified by the resolved template definition and normalized
arguments. Repeating the same application shares nominal member types and one
specialization; different arguments or a different template definition produce
different instances. Semantic checks reject invalid targets, arity, bounds,
value kinds and types, scope, and cycles with **E0850**–**E0853** and
**E0855**–**E0857**; a specialization identity collision is an internal
compiler error (exit 101). The
value-argument example is `Examples/Modules/FactValueArguments.jet`.

An instance's member bodies are its template's text, checked once per
instance. An error in one is reported at the instance line
(`int_cache: cache<Int, 64>`), with the template text it came from as a
label. A report whose fix edits that text, such as **E0514** for a changeable
binding nothing writes, is reported at the text itself, because the edit
changes it for every instance. If it is not an error, only the template's
first instance in the module reports it. Inline-module and instance members
are named by their source paths (`int_cache.key_of`), never by their
generated identities. A type parameter bound to a built-in scalar names that
scalar as a static-call owner, so `K.parse(text)` in an `Int` instance reads
as `Int.parse(text)`.

## Composable configuration modules

A `module` declaration can contribute typed values to reserved configuration
namespaces. Several modules may share a file.

```ebnf
module       = "module" dashed-name "{" contribution* "}" ;
contribution = namespace "." dashed-name ":" expr [","] ;
namespace    = "env" | "image" ;
dashed-name  = ident { "-" ident } ;
```

Package, module, image, and environment names may use kebab case, for example
`web-app: module`, `env.web-tools`, and `image.devhost-oci`. A hyphen joins
segments only when it is adjacent to both; `a - b` remains subtraction. Code
identifiers—variables, fields, types, and functions—remain plain identifiers.
Leading, trailing, and doubled hyphens are invalid.

Automatic discovery skips a declaration whose declared name begins with `_`:
`_name: module { ... }`. An explicit `use project._name` is still allowed under
ordinary visibility rules. The name, not the filename or scan order, controls
discovery; `jet project parts --skipped` lists omitted declarations. Duplicate
declared names conflict even when one is omitted from discovery. `jet project parts` names each part by its path in
the name ledger, the spelling hover, reflection and diagnostics use: a file is
its module path (`one.jet` is `one`) and a declared module follows it
(`shapes.jet`'s `geo: module` is `shapes.geo`).

The reserved role namespaces are `env` (an `Env` development environment) and
`image` (an OCI image). An `env.<name>:` contribution uses the ordinary
expression parser, usually an `Env{ ... }` struct literal. A string prompt is
shorthand; the structured `Prompt` value selects label/path and stripping
modes. The shell hook command is `jet env hook <shell>` for `bash`, `zsh`, or
`fish`; the hook is opt-in, restores the prior shell outside an environment
tree, and honors a non-empty `JET_ENV_DISABLE`. Activation of a trust-sensitive
environment uses the normal trust gate.

### Images and package adapters

An `image.<name>:` contribution describes a Jetpack OCI image. `from: env.<name>`
projects a typed environment into the image. Image records may carry `services`,
`target`, `user`, `entrypoint`, `health`, `expose`, `env_vars`, `files`, and
`base`. `files` explicitly layers project-relative non-secret paths; managed
environment files and dotenv inputs are omitted.

An environment package list may contain `Pkg.adapt(name:, source:, deps:,
recipe:)`. Dependencies are realized first, and only their verified executable
members are available to a `Recipe.build` `.exec` step. `Recipe.copy()`,
`Recipe.prebuilt(bin:, as:)`, and finite `Recipe.build` steps (`.fetch`,
`.exec`, `.install`, and `.install_tree`) produce ordinary hangar packages
through the same store and lock path as other packages. `jetpack add <ref>
--adapt` writes a draft adapter and does not execute upstream code.

Direct providers verify their source and closure before projection. For example,
the LuaRocks reference has the exact `<name>@luarocks#version=<version>` shape;
source SHA-256 values, dependency closure, and the qualified reference are
recorded in `.jet/lock`. Mutable refs, unsupported native-build metadata,
cycles, unsafe archive paths, source drift, and cache tampering fail closed.
Offline reuse verifies sealed Hangar output without contacting the repository.
Every provider whose metadata Jetpack federates is also a `@source` word. A
direct root without a native realization path, such as `@maven` or
`@homebrew`, fails closed instead of falling through to Nix.

Core and adapted packages can be realized without an installed Nix executable.
A reference without a pinned compatibility output reports **E1272**; foreign
flake projection uses the bounded native evaluator and reports **E1256** for
unsupported expressions. Package search and information commands read local
`.jet/discovery/index.jsonl`, provider fixtures, and Hangar metadata only;
they do not fetch. `jet env info [--env <name>] [--preset <name>] [--json]` is a
read-only report of one selected environment plan: package references, typed
service facts, jobs and checks, variables with source labels, managed files,
and integrations. It does not realize, start, or apply anything.
`jet env fetch-toolchain` downloads this jet's C toolchain pack into the Hangar
ahead of the first `jet cc`, so later C builds work offline
([`Reference/cc-driver.md`](Reference/cc-driver.md)).

The selected environment facts are also available through the existing LSP
resource bridge as `jet://environment` via `resources/list` and
`resources/read`; the bridge remains read-only and does not enter the lifecycle.

### Workspace overlays

`workspace.jet` may carry reviewed overlay policy inside `workspace: module`.
An `overlay <name> { ... }` records provider and channel swaps, package-local
source/version/flag/patch changes, and `allowUnfree` decisions. For example,
`Provider.nixpkgs(channel: "plasma-beta")` selects a provider channel and
`package("foo").patches += [patch("patches/foo.patch")]` records a deterministic
source patch. Workspace-wide unfree review uses `policy.allowUnfree`.
`jetpack override draft <ref> --patch <file>` writes source policy only; it
does not create hidden state. Patch application is deterministic unified-diff
application. `jetpack explain package-overlay:<overlay>:<package>` reports the
provider, channel, policy fingerprint, and update command from that source
policy.

### Explanations, provenance, and offline operation

Recipe failures retain per-step logs and scratch in Hangar-managed storage.
`jet logs <pkg>` and `--shell-on-fail` identify the failure surface.
`jet explain <ref>` reports store identity, provider facts, dependency and
closure edges, liveness roots, and rebuild checks. The causal forms
`jet explain why-depends|what-depends|closure|why-live|rebuild <ref>` select
one view, and `jet explain <ref> --json` emits the stable `jet.report/v4`
projection. `jet inspect provenance` reads the one lock-backed provenance
record for each dependency and shows integrity, transparency, publisher, and
build-attestation facts; present evidence is labeled `verified` or `recorded`.

Mutation output plans before applying. `-y` and `--yes` are equivalent; a
non-interactive mutation without either prints the plan and makes no change.
The plan rows use `+`, `-`, and `~` in colored and plain output.
One-shot Jetpack commands are user-owned and coordinate with file locks; they
do not require a resident daemon, a root-owned Hangar, or a privileged helper.
Linux recipe execution uses the Bubblewrap boundary and refuses an executable
action with **L0205** when that backend is unavailable; requiring the backend
through configuration reports **E1275** before launch.

`jet trust list`, `jet trust explain [<grant>]`, `jet trust grant <grant>
[--scope user|repo]`, and `jet trust revoke <grant>` operate on package, build,
environment, service, image, and fleet authority grants. Trust decisions
are `allow`, `prompt`, or `deny`; provenance requirements are `none`, `logged`,
or `attested`. The grant store accepts the existing `hash:` and `pattern:`
records. A `package.jet` authority policy may set `authority.trust`
defaults and per-profile, service, provider, and `require` decisions. An absent
`require` means `none`; unknown authority fields are manifest errors.
Lock-backed provenance reports integrity, transparency, publisher, and
build-attestation facts; present evidence is labeled `verified` or `recorded`,
and integrity failures remain **E1204**. Lints warn by default, while
`package.jet` policy can deny named lints and produce **E1293**; a tidy error
(an unused local, an unreachable arm) never stops `jet run`, `jet dev` or
`jet test`, and fails `jet check` and `jet build`. An unused import (L0103),
an unused private function (L0104) and the other cleanup, style and cost lints
(Docs/Spec/diagnostics.md) are warnings that `jet fix` prunes where a Safe edit
exists and that `--deny-warnings` refuses; a `--release` build keeps them
advisory. Host policy can narrow but not widen that rule.

Once a package is realized, realize-class operations can reuse it with
`--offline`. Network-class operations reject `--offline`; a missing local
object reports **E1276** rather than fetching.

### Services, secrets, and vault keys

An environment may declare project-local development services:

```jet
services: {
    database: { enable: true },
}
```

They are managed with `jetpack services up`, `down`, `health`, `logs`, and
`wait`. They are project-local processes, not system services.

A `secrets` map contains secret metadata or a read-time composition. The
compiler checks declaration types, duplicate names, environment labels,
policy/generator shapes, placeholders, input names, and composition cycles. A
known profile checks allowed environments; a dynamic profile defers that check
to activation. A missing required entry reports **E1263** with its name and
environment. Compositions resolve on each `core.crypto.vault.get` read and
derive the result in memory. Plans, diagnostics, logs, fixtures, snapshots,
and audit events contain names and sorted input names, never secret values.

`core.crypto.vault` persists `SigningKey` and `X25519SecretKey` behind immutable
`KeyRef<T>` handles. Reads, preparation, authorization, and commits require
`Secret`. Mutation is a compare-and-swap sequence: prepare a five-minute,
move-only `MutationPlan<T>`, authorize its exact native preview into a one-use
`VaultWrite<T>`, then consume the write and plan in order. Rotation creates a
new generation and retires the previous active generation; an exact retired
reference still loads, while a revoked reference fails before key bytes are
copied.

String secrets and typed keys share the age-encrypted `.jet/secrets.age`
artifact but use separate namespaces. Its authenticated plaintext is the
bounded `JVLT` version-2 format. The canonical `JVKW` version-1 envelope is the
portable backup format: recipient mode wraps an independent backup key for
1–16 sorted X25519 recipients, while passphrase mode uses fixed Argon2id
parameters. Both modes authenticate source repository, name, generation, record
hash, and concrete key type. Import decrypts into a short-lived
`WrappedImportPlan<T>` and then reuses native authorization and compare-and-swap
commit; same-origin imports are idempotent and revoked origins cannot reactivate.
Secret-dependent open failures collapse to `KeyWrapError.OpenFailed`. Raw
32-byte import is available only in an audited `#Unsafe` region. Headless
mutation requires `jet trust grant vault.write:<repository_uuid>`; source,
workspace, environment, DAP, and stdin are not write authority.

## Concurrency

`task` is a contextual concurrency word (`task: "…"` binds normally). `core.tasks` supplies task control and
timer helpers, and typed channels use `channel<T>()`.

### Tasks, ownership, and crossing boundaries

A task starts zero-parameter work captured from its surrounding scope:

```jet
task work()
task { work() }
```

Copyable captures are copied at closure creation; owned non-copyable captures
move, so a later use of the owner, or another turn of a loop around the task,
is **E0121**. A capture the task body moves on (an argument to a `^^`
parameter, as in `task consume(x)`, a `.move()`, or an unmarked last use) is
moved too, never copied: the owner already can't use it again (**E0121**), and
the task frees it once the body moves or drops it. A group child or a
combinator branch borrows a non-copyable capture instead (see below). A
task-boundary value must be sendable (**E1102**). Mutable or otherwise
non-sendable captures report **E1101** or
**E1102**. A `view` borrow, a struct
containing `ref` fields, a trait value, a value of a type declared `#Local`
(or a value that holds one), or a closure with non-sendable captures
cannot cross. Give ownership to a child with `task ^^name`, make an immutable owned
snapshot with `freeze`, or use `Shared` and a lock for deliberate shared
mutation.

Generic code is held to the same rule through its type arguments. A generic
function that moves a value of its type parameter into a task, out of one,
through a channel, into a parallel worker, or into an HTTP handler, directly
or by passing it on to another generic function that does, crosses that
boundary with each call's type argument. A call whose argument can't cross
there is **E1102** at the call, naming the function and the parameter: a
thread-confined value such as `Cell<T>`, or a closure the generic code
captures without giving it away.

### Frozen snapshots and consuming captures

`x.freeze()` creates one deeply immutable, owned snapshot. A task may read it
after the lexical group ends because no task can write through it. Writing the
root, a field, or an index is **E1113**. Freezing a frozen value is the
identity; freezing a value containing a lock-backed `Shared`, a resource, or
another non-clonable value is **E1114**. Other crossing failures remain
**E1102**.
The freeze site follows bindings and place projections, including captured
values. Mutating methods and write windows report the same E1113 with the
original freeze location; a control-flow merge preserves the proof only when
every reaching path carries a frozen value.

`task ^^name { ... }` consumes `name` into the child. Using `name` after child
creation is the ordinary **E0121** use-after-move (a call site likewise
uses `^` for write arguments and optional `^^name` for whole-name takes).
`Shared` and `Cell` retain their synchronized and local-only semantics.

The example and golden output are `Examples/Concurrency/FreezeCapture.jet`
and `FreezeCapture.out`; the UI fixtures of every freeze refusal are
`Tests/UI/task_freeze_*.jet`, and those of the detach rules below are
`Tests/UI/task_detach_*.jet`.

### Task completion and cancellation

`Task<T>` is `#Linear`: a bound handle owes `join` or `detach`, and its type
declares both as the consuming methods. `handle.join()` consumes the handle and
returns `T TaskFailure!`. Calling `join()` twice is **E0121**. Dropping a bound
`Task` without joining, using its result, or detaching it is **E0140**, whose
text names `join` and `detach`. Every written exit counts as a drop: a
`return` (`return Err(…)` included), a `?? return` or `!! return` route, and a `break` or
`skip` that leaves the loop body the handle is bound in each report E0140 while
the handle is unsettled. A binding whose `#Linear` value was already
consumed and is then set to `None` owes nothing until it is given a value
again; `None` written over a value that still owes its job leaves that job
owed. A propagated failure (`?`, or a fallible call's own propagation) leaves
by the failure route, as for every `#Linear` value. A failure is
`.Panicked(reason)`, `.Canceled`, or `.DeadlineBlown`. An error that leaves a
task body whose element is not a `Result` or `Option` stops the task as a panic
does: its join reports `.Panicked(reason)` with the error's text.

`task f()` whose call `f()` fails with a typed `T E!` (an `E` other than the
default `Err`) and has no other expected task type is a `Task<T E!>`: the
call's failure stays in the task's own element and never leaves the spawning
function, so the call takes no `!` mark. Its join is `(T E!) TaskFailure!` and
matches `.Ok(.Ok(v))`, `.Ok(.Err(e))`, and `.Err(failure)` directly;
`h.join() !! …` or `h.join()!` settles the task rail and yields `T E!`.
`#Task`, `#Task(.Race)`, and `#Task(.Any)` take such branches like any other. A
call on the default `Err` route and a marked `task f()!` keep passing the
failure out of the body. The example and golden output are
`Examples/Concurrency/TaskNestedJoin.jet` and `TaskNestedJoin.out`.

`handle.detach()` consumes the handle and lets the task run in the background;
it discharges the same duty. Detach is sound only when the child owns all data it
can use. A detached child that captures or returns a `view` borrow reports
**E1106**; another sendability failure reports **E1103**.

Task handles expose `pause()`, `resume()`, and `cancel()`. `tasks.yield_now()`
cooperatively yields at a wait point, `tasks.current_task()` returns the
running task's opaque `TaskID` (comparable, printable, unique among running
tasks), `tasks.cpu_ns()` reads the running task's own CPU clock, and
`sender.close()`/`receiver.close()` close channel ends. Pause holds a task at
its next wait point until `resume()`; it is scheduler state, not a flag the
application must poll. A task that reaches no wait point, such as a loop
that only computes, keeps running under the default pause. Task failure uses
`TaskFailure`.

`receiver.try_receive()` takes one buffered value without waiting and is
`None` when nothing is buffered. It never closes the channel, so a drain
loop stops at Empty and a value sent later is still read. On a drained
receiver `is_ready()` is true only once the channel is closed, and
`is_canceled()` is true only when the receiving end closed it, by
`receiver.close()` or `tasks.cancel(rx)`, not when the senders did. A
producer that fails reaches its joiner as `TaskFailure`; the values it sent
first stay readable.

`pause(mode: .CheckLoops)` is the strong pause. Its
argument is the compiler-owned enum `TaskPauseMode`: `.WaitPoints`, the
default, or `.CheckLoops`. A strong pause also holds the task at its next
check. Every loop iteration starts with a check, and so does every call of a
function that can call itself, directly, through other functions or through
a function value. The return from a call that can stop is also a check. Every
engine and optimization level lowers the check from the same rule. Until
some task is stopped from outside, interrupted, canceled, given a deadline,
strongly paused or asked for its turn, the native check that starts an
iteration or a call costs one load and one branch.

Cancellation is preemptive at wait points and at checks. The wait points are channel send and receive,
`time.sleep`, task join, a select arm, and I/O. A canceled task unwinds at
the next wait point or check, whichever comes first, and runs Drop-backed
cleanup, so a loop or a recursion that only computes stops at its next
iteration or call. A task canceled before it starts never runs its body: its
join reports the cancel. A `#Shield` holds a cancel that comes while the task
is inside the block until the block ends. A canceled
receive unwinds instead of returning `Closed`. A busy race loser stops at its
next iteration, so `#Task(.Race)` returns once its winner does. A canceled
`#Task` member reports `Canceled`. Canceling a task also cancels every
unfinished child of each `#Task(.Group)` it has open outside `#Shield`, and
through their own groups every unfinished descendant, even when the cancel
arrives while the task waits at a group's closing brace.
A deadline (`#Deadline(limit)`, `task.timeout`) that passes is delivered
the same way: at the next wait point or check, as E3003, so a handler busy in
a loop stops at its deadline. A timer marks the task when its deadline
passes; until then the check each loop iteration or recursive call starts
with reads no clock.

When `run` returns, the runtime cancels every live task, however many there
are, and keeps running them until none is queued, ready or running, or until
1 s of monotonic time has passed; the process then exits with `run`'s status.
A task waiting at that point unwinds at its wait, and a task busy in a loop or
a recursion at its next check; each runs its cleanup. A task that reaches
neither a wait point nor a check within the second is abandoned, and the process
exits around it. Leaving tasks parked at exit is not an error. An explicit
`process.exit` or a fatal stop neither cancels nor waits.

`#Shield { ... }` defers cancellation or a blown deadline until the lexical
critical section exits. It takes no arguments, nests, and always restores its
state through an RAII guard on return, error propagation, or unwinding. An
expired deadline is delivered before a pending cancellation at the outermost
normal exit. Outside a task it is a transparent block; at comptime it has no
scheduler effect. Cleanup reached during an unwind completes its wait normally
rather than starting a second unwind; a failure already propagating is not
replaced. Generator completion notification still runs while its producer is
canceled.

### Channels

`channel<T>()` returns a linked sender and receiver and is normally destructured
at the call site:

```jet
{ sender: tx, receiver: rx }: channel<Int>()
tx.send(7)
value: rx.receive() !! panic("channel closed")
```

A second sender is made with `tx.copy()`; there is no combined channel value from
which to fetch one. `send` moves its value into the channel, and
`receive() -> T Closed!` waits until a value arrives or all senders close.
A send the channel refuses, because every receiver has closed or the waiting
sender was canceled, fails with core.prelude's `SendError<T> { value: T }`,
which hands the unsent value back: `tx.send(job) !! retry(err.value)`. A bare
send propagates it, and it converts to the default `Err` as
`send on a closed channel`. A bare receive likewise passes its `Closed` up,
and it converts to the default `Err` as `receive on a closed channel`. A
value still queued when the channel is freed is freed with it, and freeing
runs the value's drop.
Channel payloads must be sendable (**E1102**). `channel<T>(capacity: N)` adds a
bounded buffer of `N >= 1` values; a literal capacity below 1 is **E0395** and a
run-time capacity below 1 stops the program, never clamping. Seed a channel with
`N` tokens when at most `N` workers may be
active; `Examples/Concurrency/Parallel/BoundedWorkers.jet` demonstrates the
pattern.

### Session protocols (`Protocol{…}`)

An ordered two-party message exchange is declared with Core's `Protocol` DSL
(`core.tasks.protocol`), one message per line or `;`:

```jet
use core.tasks.protocol.[Protocol]

Payment: Protocol{
    client: Hello(version: Int)
    server: Ack(session: Int)
    client: Charge(cents: Int)
    server: Receipt(id: Int)
}
```

Each line names the sender (`client` or `server`; any other sender word is
E0154), followed by a PascalCase message name and optional `snake_case` fields
(E0357 on invalid casing); a message with no fields may omit `()`. A message may
not reuse the generated member names (`Client`, `Server`, `Link`, `Wire`), and a
field may not be named `self`.

The binding expands into:

- two `#Linear` typestate handles, `Payment.Client` and `Payment.Server`, whose
  `States{…}` members advance one state per step (`S0 -> S1`, …);
- one struct per message (`Payment.Hello{version: Int}`, …), with field names
  and types checked at their written spans; and
- a shared link (`Payment.Link`) opened with `Payment.Link.open()`.

`Payment.Client.client(link)` and `Payment.Server.server(link)` open the two
handles in `S0`. The sending side calls `Hello(version)` and the receiving side
calls `recv_Hello(fn(msg: Payment.Hello) { … })`; each consumes its handle and
returns the next state (or settles the final step), so out-of-order sends or
receives fail typestate checking (E0150) and abandoned handles fail linear-duty
checking (E0140). Examples:
[`Examples/Concurrency/Protocol.jet`](../../Examples/Concurrency/Protocol.jet)
and
[`Examples/Types/ClauseSublanguageMarkers.jet`](../../Examples/Types/ClauseSublanguageMarkers.jet).

### Bounded buffering law

Jet bounded buffers preserve accepted values and apply backpressure by default.
Only `AsyncEvent` may discard a payload, and only when its immutable
`AsyncPolicy` explicitly chooses `DropNewest` or `DropOldest`. `Block` waits
and preserves the payload. A channel is typed work transfer; its capacity
bounds queued memory and producer pressure. An `AsyncEvent` is an asynchronous
many-subscriber occurrence stream, so its explicit pressure choice is visible
in its dispatch report. No other primitive gains an overflow option.

Both queue APIs call the numeric bound `capacity`:
`channel<T>(capacity: N)` and `AsyncPolicy{ capacity: N, overflow: ... }`.
Channel capacity supplies backpressure only; channels have no drop policy.

| Primitive | Full behavior | Buffering law |
| --- | --- | --- |
| `channel<T>(capacity: N)` | `send` waits for receiver space; a deadline or cancellation wakes the wait. | Preserve work-queue values in FIFO order; capacity bounds queued memory and producer pressure. |
| `AsyncEvent<T, E>` | `Block` waits; `DropNewest` drops the new attempt; `DropOldest` drops the oldest queued attempt. | The only explicit loss path; the report exposes acceptance and terminal state. |
| A service worker mailbox | Full delivery waits under a deadline or returns `Full`. | At-most-once, per-sender FIFO; no silent drop. |
| Buffered file handles | Read and write calls block or flush; there is no Jet queue or drop policy. | Bounded-memory stream; caller pace controls progress. |
| Terminal streams and HTTP `Body` | OS or socket backpressure controls blocking reads and writes; body limits reject over-limit input. | Accepted transport bytes are preserved; overflow is not dropped. |
| Encoding readers/writers and `DataStream` | `next`, `write`, and `flush` block; `EncodingLimits` and `DataLimits` bound retained work. | A bounded pull/push stream, not lossy delivery. |
| Log sinks | No public bounded queue, capacity, or overflow policy; writes and `flush` are explicit. | Sampling and disabling are explicit emission controls, not silent buffer loss. |

`Queue`, `PriorityQueue`, `Cache`, and `Bytes` capacity fields describe storage,
not concurrent producer/consumer buffering. Host-internal queues for browser
events, HTTP admission, observation, and tooling are implementation limits, not
Jet primitives. A future lossy log sink requires an explicit owner decision.

### Deadlines and teaching diagnostics

`#Deadline(limit: Duration | Instant)` bounds the waits of a block
(`#Deadline(200ms) { ... }`) or of a whole function body (`#Deadline(5s)`
written on the function). A `Duration` counts from entry; an `Instant` is the
point on the monotonic clock (`time.instant()`) the work must finish by. A
nested deadline can only shorten the one in force: the earliest wins, and the
enclosing deadline returns when the block or function exits.
Wait and I/O points inherit it, including task joins, channel receive,
`time.sleep`, and network reads and writes. An expired wait whose operation
returns a typed error (a network read, an HTTP request) returns it; any other
wait emits **E3003** and exits with the runtime error code.
A join that starts before the deadline returns the result of a task that
has returned, even when its joiner wakes only after the deadline; it emits
E3003 for a task still running or stopped at the deadline.
A typed timeout delivers that deadline. The loop and call checks do not deliver it again, so the code can handle the error.
A later wait point still does, and so does a deadline that is set or
restored after it.

Code reads the task context as `context.<field>`.
`context.deadline` is the installed absolute wall-millisecond deadline as an
`Int?`, `None` outside every `#Deadline` block or function and `task.timeout`;
a task reads the deadline it was spawned under. `context.thread` is the
running thread's index as an `Int`: 0 on the main thread, 1 up on the task
pool's carrier threads, numbered densely in the order they start (a carrier
that starts after one retired takes the index it left), and -1 on any other
thread, such as a host thread that calls in. A fiber reads its carrier
thread's index. A read in source reaches `Context.Read` on every tier. It
needs no grant, and a row or ceiling names it like any effect, so a `-[]>`
function that reads the context is E0740, while one written
`-[Context.Read]>` reads it freely. The input is the task's current context
record. A module value that reads it is E0643, a block value that reads it
computes at run time, and a `#Memo` key holds each field the function can
read. Compile-time code runs under `Context.Read`, so a `#run` may read the
context too: it reads the build's root context, where `context.thread` is 0,
`context.deadline` is `None` and every key holds its default. A field this
section doesn't describe is
**E0302**. `context` is the short name of the Core module `core.context`:
the bare name reads the task context only where nothing in scope is named
`context`, and an import of the module reaches it under any local name.
`use core.context` reads `context.deadline` as the bare name does, and
`use ctx: core.context` reads `ctx.deadline` and every other field the same
way. A local that takes the import's name hides it by the ordinary scoping
rule.

A C callback reads no context. C calls it on a thread it chooses, where no
Jet task runs and there is no context record. A `context.<field>` or
`context.get(key)` read in the body of a function or lambda passed as a C
callback is **E3218**, which names the read and the callback. A call is
already outside the callback subset (**E3203**), so no
callback reaches a read through a function it calls.

A package declares its own context values with `#ContextKey` on a module
constant: `#ContextKey request_id: 0`. The key is snake_case, and its value
is the default. `#Context(request_id: 7) { ... }` sets the key for the
block, which must be given a value of the key's type. Nested blocks shadow
the outer value and restore it on exit, including an early exit or a stop.
`context.get(request_id)` returns a copy of the innermost value set for the
key in the current task, or the default when no block set it. Like a field
read, it reaches `Context.Read`; a module
value that reads a key is E0643 and a `#Memo` key holds its value. A task
spawned inside the block keeps the values its parent had set, even after the
block ends. A key's identity is its constant, so an
imported key is the same key. A `#Context` label or `context.get` argument
that names no context field and no key is **E0761**. So is a key named
`allocator`, `logger`, `deadline`, `scratch`, `on_stop`, `print`, `thread`,
`trace` or `get`, and so is a mutable or `#Persist` key.

`#Context(allocator: a)` takes a `core.mem` allocator value: an `Arena`,
`Bump`, `Pool` or `Fixed`, `context.scratch`, or a value whose type
implements `mem.Allocator` (any other value is **E0762**; a type
parameter's value is not one). A `Bump`, `Pool` or `Fixed` is only
evaluated: collections and boxes allocate from the program heap inside the
block as outside it, and allocating from it means calling it
(`bump.alloc(v)`). An `Arena`, `context.scratch` or a `mem.Allocator`
value serves the block: the list buffers, boxes, recursive links and text
that the block's code makes, in the functions it calls too, come from `a`.
The text is what interpolation, `+`, `+=`, `to_string` and `join` build. A
list or text grows from the allocator that holds it. Closures, trait
objects, maps, sets, caches, `Shared` cells and channels use the program
heap. A `mem.Allocator` value serves each value through `a.allocate` at
align 8, and each goes back through `a.release(block)` when dropped.

`context.allocator` is the current allocator as a `mem.Allocator` value. It
holds no state: each `allocate`, `release` and `resize` call goes to the
allocator current where the call runs, the innermost `#Context(allocator:)`
block's, else the program heap, so the value is the same wherever it is
read, passed or kept. A block's allocator is a value of a type that
implements `mem.Allocator`, so `#Context(allocator: context.allocator)`, a
`mem.Allocator` value, is **E0762**.

`context.scratch` is the task's scratch arena. An `Arena` and
`context.scratch` serve a block from one contiguous reservation of their
own, whose pages the system commits on first touch: each value is the next
bytes, dropping one frees nothing, and the block's end rewinds the
reservation to where it stood when the block began, so nested blocks over
the same arena are nested marks. While a nested block over the same arena
is open, a value that moves into or grows in the enclosing one, and every
value once the reservation is full, comes from the program heap.

A value that leaves
the block goes into the allocator of the place it goes to: a write
into a value made before the block, a push or other store into an older
container, a `return` or `break` out of the block, a send, a task's or
escaping closure's capture, a module or `#Persist` store, and a `#Memo`
entry. That allocator is the one whose blocks hold the destination's
address; a destination on the program heap, such as a map's entries or the
memo store, takes the heap. When a write into a variable made before the
block or through a `^` parameter, a `return` or a `break` creates the value
it takes out (a call, an interpolation, a literal, a concatenation or a
`.copy()`), that expression runs with the destination's allocator current:
the value is built there from its creation and nothing is copied when it
leaves. Any other value that leaves first moves there. The block lends `a`
and keeps it in place until it ends: resetting, assigning or moving `a`
inside the block is **E0204**. On
every exit, including an early exit or a stop, the enclosing allocator is
current again. The blocks `a` answers must lie in a `mem.Region` it reserved;
one outside every region counts as a refusal, and a refusal is out of memory
unless the operation reports it (`try_push`). A stop inside `a.allocate` or
`a.release` stops the task at its next stop check, and the value being made
comes from the program heap. Values a runtime routine builds whole, such as
the text a Core routine reads or converts, the allocator's own allocations,
tasks the block starts and checked mode use the program heap; a task starts
with a scratch arena of its own.
Inside a `#Context` block that names no allocator, a growing call (`push`,
`append`, `insert`, `add` or `add_new`) is lint **L0506**.

Reading `context.scratch` as a value borrows the task's scratch arena. The
read is a view of a `mem.Arena`: `context.scratch.alloc(v)` and a variable
bound to the read (`s: context.scratch`, then `s.alloc(v)`) allocate from
the task's arena, and `alloc` answers a view into it, as it does for any
`Arena`. Dropping the read value, or a value `alloc` answered, frees
nothing; the task frees its arena when it ends. The read and the views it
answers may not leave the region: returning one, or binding a second name
to a variable that holds one, is **E0631**, and a reset of the arena ends
every view into it (**E0632** at a later use).

`context.logger` is the task's `log.Handler`. It is core.log's own
`#ContextKey logger`, so `#Context(logger: h)` sets it like any key and
`context.logger` reads it as `context.get(logger)` does. A program that
spells either form loads core.log. Unset, it is `log.handler(.Info)`, the
`info` threshold in the JSON line layout. `log.info` and the other emitters
do not consult it; `log.handle(context.logger, event)` applies it.

`context.on_stop` is the task's stop handler, a `fn(debug.Stop)` from
core.debug (imported under another name, such as `use dbg: core.debug`,
where the prelude's `debug` is also called). The runtime calls it once at
the start of every stop: a panic, a failed `assert` or `assert_eq`, a
contract clause, a list index out of bounds, a shift past the width, a
reached `todo()`, and every other runtime stop. It runs before the stop
reports and unwinds. The `Stop` it gets holds the reported `message` and a
`kind` (`StopKind`: `Panic`, `Assert`, `Contract`, `Bounds`, `Shift`,
`Todo`; other runtime stops are `Panic`). `#Context(on_stop: f)` sets the
handler for the block and the tasks spawned there, nested blocks shadow it
and restore it, and `context.on_stop` reads it. Unset, it does nothing.
While a handler runs, the enclosing block's handler is current, so a stop
inside a handler reaches that one and never the same handler again. The
stop goes on when the handler returns. Stops inside served comptime code
run no handler. A program that spells either form loads core.debug.

`context.trace` is the calling task's Jet frames as a `[SourceLocation]`,
innermost first: the reading function, then its callers, down to the task's
or thread's entry. The runtime walks the same frame chain and reads the same
location table (`.debug_jetline`) as the panic and fault reports, so a record
names the function, file and line that a report's frame line does. A frame
the table doesn't hold, such as the runtime's own, has no record. A record
names no column or module, so `column` is 0 and `module` is `""`. A release
image keeps the table when its program reads the trace, so every tier gives
the same records. The optimizer never inlines a function that reads it, but a
caller inlined into its own caller has no frame of its own. `#Context` does
not set it. As with every context field, a `#Memo` function that can read
`context.trace` keys its results on it: a call from the same frames can hit,
and a call from other frames misses. A program that spells it loads
core.debug.

`context.print` is the task's print style, a `term.PrintStyle` from
core.term with these fields and defaults: `int_base: PrintBase` (`Binary`,
`Octal`, `Decimal` or `Hex`; `.Decimal`), `int_min_digits: Int` (0),
`float_digits: Int?` (`None`), `list_separator: String` (`", "`) and
`field_names: Bool` (`true`). `#Context(print: term.PrintStyle{int_base:
.Hex, int_min_digits: 4}) { ... }` sets it for the block and the tasks
spawned there, and nested blocks shadow it and restore it. Under the style,
`print` shows an Int or fixed-width integer (other than a `U64`) in
`int_base` with its digits zero-padded to `int_min_digits` after the sign,
a Float with `float_digits` decimals rounded to nearest, ties to even (its
ordinary text when `None`), list and tuple elements joined by
`list_separator`, and a generated struct or variant rendering without its
labels when `field_names` is false: `Point { 3, 4 }`. Core.text.fmt's radix
and decimal formatting makes the text, so `print(255)` shows `00ff` where
`fmt.hex(255, 4)` gives it. A String argument is already text and prints
unchanged, so `print("x = {255}")` shows `x = 255`; interpolation, Debug,
`to_string`, `eprint` and the text of a Display implementation
do not read the style. The defaults print as a program without a block
does. A program that spells either form loads core.term.

`context.interaction` is the task's interaction provider, a `core.term.Interaction`
trait object (`ask`, `choose`, `confirm`, `secret`, and `progress`) whose
default implementation is `core.term.TerminalInteraction`. `#Context(interaction:
provider) { ... }` installs any type implementing `core.term.Interaction`
(such as a scripted test harness, GUI dialog adapter, or agent tool-call
bridge) for the block and any tasks spawned inside it, and restores the
enclosing provider on normal exit or early return. `core.term.ask`,
`readline`, `choose`, `confirm`, `secret`, `input_secret`, and `progress`
all delegate to `context.interaction`. `core.term.guided_page` asks for a
page of typed fields: as an in-place form on a terminal (`Editor`), one
labeled question per line on a `dumb` or unnamed terminal and through any
installed provider (`Lines`), and not at all (`Closed`, returning `Ended`)
when standard input or standard error is not a terminal, `CI` is set or the
output is for a machine. A `#CLI` parse that only lacks inputs asks for
them this way (`core.args.cli_guided`): the pages derive from the same spec,
and the answers become argv words for the same parse, so a guided run
accepts exactly what argv would and nothing runs before the entry
dispatches. Stateful providers
implement the immutable `self` methods with a `Shared<State>` cell so prompt
state stays synchronized across copies and spawned tasks. A program that
spells `context.interaction` or `#Context(interaction: ...)` loads `core.term`.

`context.dir` (`String`) and `context.env` (`[String:String]`) are the
current task's working directory and effective environment.
`#Context(dir: build_root, env: {CC: "clang"}) { ... }` sets them for the
block and any tasks spawned inside it, and restores both on normal exit or
early return. `dir` accepts either a `String` or a `core.files.path.Path`;
a relative `dir` resolves against the enclosing task's working directory.
`env` accepts either a `[String:String]` map or the shorthand record literal
`{NAME: "value", ...}` whose field names become environment variable keys,
overlaying the enclosing task's environment while leaving unmentioned keys
inherited. Inside the block, every relative filesystem and database path
(`core.files.*`, `core.db.open`, `core.sys.current_dir`, `core.files.cwd`),
every environment read (`core.sys.get`, `core.sys.environment`,
`core.sys.vars`, `core.process.env_get`, `context.env`), and every spawned
child process (`core.process.cmd(...).run()` — inheriting both `dir` and
`env`, with relative `.cwd(...)` resolved against `context.dir` and explicit
`.env(...)` / `.env_clear()` taking precedence) resolves against the task
context. Imperative updates (`core.sys.set_current_dir`,
`core.sys.set`, `core.sys.unset`) mutate only the current
task's context frame and never call OS `chdir(2)` or mutate process-wide
environment state, so parallel tasks and tests setting different directories
or variables run concurrently without interference. A program that spells
`context.dir`, `context.env`, `#Context(dir: ...)`, or `#Context(env: ...)`
loads `core.sys`.

### Effect provider traits (`#Effect`)

A service can declare its operations and its effect name in one trait marked
`#Effect`:

```jet
#FX(Time)
#Effect(parent: Time, access: .Reads, action: "reads the clock", default: SystemClock)
Time: trait {
    now_ms: fn(self) -> Int,
    monotonic_ns: fn(self) -> Int,
}
```

- **Metadata fields**: `#Effect` accepts optional `parent:` (an open effect,
  service root, non-deny-only vocabulary leaf such as `Env.Read`, or package
  effect), `leaf:` (dotted leaf name under `parent`), `access:` (`.Reads`,
  `.Adds`, or `.Replaces`), `irreversible: Bool`, `swappable: Bool` (default
  `true`), `deny_only: Bool`, `expert: Bool`, `action: String`
  (plain-English phrase for notices and authority prompts), and `default:`
  (a zero-field provider struct implementing the trait used when no `#Context`
  override is active).
- **Ambient dispatch**: calling `Time.now_ms()` on an `#Effect` trait charges
  `Time` to the enclosing function's effect row and dispatches to the
  innermost `#Context(Time: handler)` on the current task's context chain,
  falling back to the trait's `default:` provider when no override is active
  (the 9 `core.effects` service roots load on demand without an explicit import).
- **Installation and static discharge**: `#Context(Time: handler) { ... }`
  installs any value implementing `Time` (passing a non-implementing type is
  **E0762**), restores the enclosing handler on every exit (normal exit,
  `return`, `?`, or stop), and transforms the block's effect row:
  - A concrete handler `H` discharges `Time` and substitutes the concrete
    effect row of `impl Time for H` (so a pure `FixedClock` discharges
    `-[Time]>` to `-[]>`, while a `TracingClock` whose `now_ms` uses `-[IO]>`
    substitutes `-[IO]>`).
  - An opaque trait-object handler preserves the trait's effect ceiling so a
    denied effect can never be laundered.
  - Non-swappable structural/deny-only effects (`Unsafe`, `Panic`, `FFI`,
    `Meta.*`, `Mem.Rc`/`Stack`, or any `#Effect(swappable: false)` trait)
    cannot be installed in `#Context` (**E0782**).
- **Owned vs borrowed handlers and concurrency safety**:
  - `self`-only `#Effect` traits (including all `core.effects` service traits)
    accept owned installs `#Context(Time: FixedClock{at_ms: 1000})` and are
    safely inherited by spawned tasks.
  - Stateful `^self` traits and borrowed installs `#Context(AuditLog: ^buf)`
    pin the borrowed local for the block (**E0204** on move/alias) and cannot
    escape into a spawned task or returned closure (**E0783**).
- **Core service providers (`core.effects`)**: `core.effects` provides
  `#Effect` traits, host default providers, and pure deterministic test fakes
  for `Time` (`SystemClock`, `FixedClock`, `SteppingClock`), `FS`
  (`HostFS`, `MemoryFS`), `Rand` (`SystemRandom`, `SeededRandom`),
  `Env` (`HostEnvironment`, `MemoryEnvironment`), `IO`
  (`HostConsole`, `BufferConsole`), `Log` (`HostLogger`, `BufferLogger`),
  `Net` (`HostNetwork`, `StubNetwork`), `DB` (`HostDatabase`,
  `MemoryDatabase`), and `Exec` (`HostProcessRunner`,
  `StubProcessRunner`). See
  [`Examples/ErrorsAndEffects/Effects/EffectProviderTraits.jet`](../../Examples/ErrorsAndEffects/Effects/EffectProviderTraits.jet).

### Breadcrumb frames (`#Frame`)

`#Frame(text: String) { ... }` pushes one task-inherited breadcrumb frame onto
the task's context chain for the lexical duration of the block and pops it on
every exit path (normal exit, `return`, `?`, or panic). One shared frame stack
feeds all four observability surfaces:

- **Errors (`Err` and `!("note")`)**: fresh `Err` values automatically
  snapshot active `#Frame` entries (with file and line) into their context
  frames; call-site `!("note")` annotations remain supported alongside them.
- **Structured logs (`core.log`)**: text log lines append
  `frames=[outer > inner]` whenever frames are active, and JSON lines record
  `"spans":["outer","inner"]`. Explicit `core.log.span(name)` scopes push and
  pop on the same task-inherited frame stack.
- **Profiler samples and zones (`core.perf`, `jet perf`)**: active `#Frame`
  blocks and `core.perf.zone(name)` intervals record on the same frame stack;
  `jet perf view` correlates CPU samples across frames and zones and renders
  breadcrumb paths in the same `frames=[outer > inner]` form.
- **Debugger (`jet debug`)**: live breakpoint stops, crash dumps, and `bt`
  read active frames from the stopped task's context chain and display
  `frames=[outer > inner]`.

Spawned `task { ... }` children inherit their parent's active frame stack at
spawn time by reference without copying. See
[`Examples/ErrorsAndEffects/Errors/FrameBreadcrumbs.jet`](../../Examples/ErrorsAndEffects/Errors/FrameBreadcrumbs.jet).

### Parallel collection adapters

Lists expose `para_map`, `para_filter`, `para_partition`, and `para_fold`.
The older `par_*` spellings are not aliases. Map and filter preserve source
order. `para_partition` returns `{false_: [T], true_: [T]}` with source order
within each side.

All four use one bounded indexed chunk engine. Chunk boundaries are stable;
worker count does not exceed available host parallelism; scheduling cannot
change result order. `para_fold(seed_factory, step, merge)` creates a fresh
accumulator per chunk, steps each chunk in source order, and combines partial
results with a deterministic adjacent-pair tree. Empty input calls the seed
factory once. The seed must be an identity for `merge`, and `merge` must be
associative; without those laws the tree remains deterministic but is not a
portable parallel reduction. A one-chunk plan runs on the caller thread.
A start written as a value (`para_fold(0, step, merge)`) is **E0452**, whose
fix wraps it as `fn() { 0 }`; `jet fix` applies the wrap only for a constant
start. A call with a start and a step but no merge is **E0104**, which names
the missing merge and offers no edit, since a merge can't be guessed from the
step's types.

If multiple callbacks fail, each chunk stops at its first failure, all started
chunks are joined, and the operation reports the failure at the lowest source
index, independent of completion order. It returns no partial collection or
fold accumulator. Effects already performed outside the returned collection
are not rolled back. Ordinary mutable captures, hidden callback capture facts,
non-sendable values, and function-typed worker values are rejected with
**E1101** or **E1102** before code generation; there is no implicit
serialization or capture merge.
Workers may borrow sendable mutable module globals for reading with zero copies,
while direct or transitive writes to changeable module globals report **E1101**.

### Structured tasks and combinators

The `#Task` marker writes structured concurrency. `#Task { … }` (mode `.All`,
the default, also written `#Task(.All) { … }`), `#Task(.Race) { … }` and
`#Task(.Any) { … }` run branches, each branch starting one child;
`#Task(.Group) { … }` opens a task group. `task` spawns one child.

```jet
one: task work()
two: task { work_again() }
results: (#Task { work_a(), work_b() }) !! []
winner: (#Task(.Race) { fast(), slow() }) !! panic("every racer failed")
first: (#Task(.Any) { read_cache(), read_network() }) !! fallback
```

`#Task` waits for every branch and fail-fast cancels remaining children.
`#Task(.Race)` returns the first successful result and cancels losers.
`#Task(.Any)` returns the first completed result and cancels the remaining
children. The combinators consume their children and have no handle-list twin.

`#Task` may name all branches:

```jet
results: (#Task {
    text: load_text(),
    count: count_items()
}) !! panic("#Task failed")
print(results.text, results.count)
```

The named form returns an anonymous named tuple or record. Named and positional
branches cannot be mixed; that is **E1117**. Child evaluation and assembly
retain source order. `.Race` and `.Any` remain positional.

`name: #Task(.Group) { ... }` creates a lexical group; the name is optional
(`#Task(.Group) { ... }`, `#Task(.Group, limit: n) { ... }`) and is needed only to
pass the handle to a `Group` parameter. `name: #Task(.Group, limit: n)
{ ... }` limits active children; a limit below one is clamped to one before
admission. `name: #Task(.Group, stack: bytes) { ... }` gives each child at least
`bytes` of stack, and the groups and tasks a child opens inherit it unless
they name their own; every other task gets the system's stack size (the soft
`RLIMIT_STACK`), at least 8 MiB. The runtime caps a request at 8 GiB, and
under a finite address-space limit at a hundredth of it; a constant `stack:`
outside 1 byte to 8 GiB is **E0112**, and a web target refuses any task group
(so any `stack:`) with **E-WEB-UNSUPPORTED**, since a browser task has no
thread or stack of its own. Both
arguments may be given, in either order, at most once each. The group owns and joins every child created in its
body, and its closing brace waits for all of them however the body is left.
How the group reads its own block exit decides whether it cancels them
first: a failure leaving the block (a `return Err(…)` or a `!` propagation
on the function's `E!` rail) or a stop unwinding it (panic, trap, exit,
deadline, or a cancel of the opener outside `#Shield`) cancels the
unfinished children, joins them, and then continues the failure or the
stop; a fallthrough, `return`, `break` or `skip` waits for them without
canceling. A failure caught inside the block (`!!`) and an absent Optional
leave the block ok, a labeled `break` across several groups leaves each
of them ok, and a group inside `#Transact` left by `return` waits. A
failure crossing nested groups cancels the inner group's children first,
then the outer group's. A cancel of the task that opened a group reaches
the group's unfinished children (see the cancellation rules above); the
closing brace waits for all of them, and then the task unwinds as
`Canceled`. A group opened inside `#Shield` is not reached by its opener's
cancel, so it waits. `g.cancel()` cancels every unfinished child of the
named group `g` now, those a helper spawned through a `Group` parameter
too; a child spawned into `g` afterwards starts canceled, and the closing
brace still joins them all. `cancel` is a group's one method: any other is
**E0102**. A `Group`
may be passed directly as a free-function or method parameter:

```jet
add_work: fn(group: Group, value: Int) {
    task value + 1
}

Crawler: struct {
    step: Int,

    add_stepped: fn(self, group: Group, value: Int) {
        step: self.step
        task value + step
    }
}
```

`Group` is not allowed in a struct field, return type, local annotation,
lambda parameter, alias, or aggregate. A lambda cannot capture the group
handle. A method receiver does not retain the group, and a spawn through a
`Group` parameter still owns its captures.

#### The `#Task` marker

Branches of `#Task`, `#Task(.Race)` and `#Task(.Any)` are separated by commas
or by lines. `#Task(.Group)` takes `limit:` and `stack:` after the mode
(`#Task(.Group, limit: 4) { … }`); `g: #Task(.Group) { … }` names the handle
for a `Group` parameter. Inside a group body, or in a function that takes a
`Group` parameter, a bare `#Task { … }`, `#Task value` or `#Task ^^name { … }`
spawns one child exactly as `task` does; an explicit mode there still opens
branches. Elsewhere a bare `#Task` opens branches, so a `#Task value` or
`#Task ^^name` spawn with no enclosing group, and any mode other than `.All`,
`.Race`, `.Any` or `.Group`, is **E0003**. The `#Task` marker is the one
spelling of branches and groups: `task.` takes only `timeout`.

```jet
both: #Task { square(3), square(4) } !! panic("#Task failed")
winner: #Task(.Race) { fast(), slow() } !! panic("every racer failed")
#Task(.Group, limit: 2) {
    a: #Task square(11)
    print(a.join() !! panic("square failed"))
}
g: #Task(.Group) {
    add_work(g, 41)
}
```

`join()` is `Task<T>.join() -> T TaskFailure!`; its failures are `.Canceled`,
`.DeadlineBlown`, and `.Panicked(reason)`. `TaskOutcome`, `TaskStatus`,
`.trace()`, and `.exception()` are not part of this interface.

#### Borrowed captures in a group child

A lexical group joins every child before its block returns. A child may borrow
an owner that remains accessible through that join. Reads are unrestricted;
write borrows require a proof of non-overlap. Distinct fields and distinct
constant indexes are disjoint, while dynamic places are overlapping. Two
children reaching one place report **E1101**.

A non-copyable capture, such as a function value or a struct holding one, is
borrowed the same way and is never taken from its owner: a loop that spawns a
child calling the same function value on every turn keeps that value. A
branch of `#Task`, `#Task(.Race)` or `#Task(.Any)` borrows reads the same way
until the combinator returns. A child takes a non-copyable capture it writes,
or one whose owner the group cannot outlive, as any task does.

A view or write window whose owner outlives the group is borrowed the same
way: a child that captures it holds a loan on the place it looks into until
the join, and its elements must be sendable. The halves of `split_write` and
windows over constant ranges that do not meet are disjoint. Two children
holding one written window, or a parent read of the lent place inside the
group, report **E1101**.

An owner declared inside the group drops before the group can join it, and a
`Group` passed as a parameter joins in another frame; both cases report
**E1102**. Channels and task bodies still require sendable owned values.

Mutable module globals (`^name: value` and `#Persist ^name: value`) participate
in the same group-loan discipline. Inside a lexical `#Task(.Group)`, children may
borrow sendable mutable globals for reading with zero copies and may disjointly
write separate globals (or provably separate projected places) until the group
joins; direct or transitive sibling conflicts, or an opener read or write while
a child holds a global loan, report **E1101**, and detaching a group child that
borrows a mutable global reports **E1106**. Branches of `#Task`, `#Task(.Race)`,
and `#Task(.Any)` may borrow sendable globals for reading while refusing direct or
transitive writes with **E1101**. A task started outside a lexical `#Task(.Group)`
(or through a `Group` parameter) can outlive its starter and cannot directly or
transitively read or write a mutable module global (**E1102**); pass a value in,
freeze a snapshot, or share state through `Shared{…}`. See
`Examples/Concurrency/GlobalStateSafety.jet` and
`Examples/Concurrency/GlobalStateSafety.out`.

### Select and scheduling

A select is a subjectless `if` table. Each arm head binds a value and names a
source; the comma marks the wait. A bare `Bool` arm is rejected rather than
being interpreted as a source. `after` takes a duration literal and fires
when no source is ready by that duration. An optional `else` makes the wait
non-blocking.

```jet
if {
    job, jobs    -> handle(job)
    msg, control -> obey(msg)
    after 100ms  -> retry()
}
```

The table compiles to one wait, so testing a source and then reading it cannot
race. Cancellation at the wait follows the cancellation rules above.

The scheduler is M:N: tasks park at channel, timer, and I/O waits instead of
blocking OS threads. Native pollers are `epoll` on Linux, `kqueue` on macOS and
BSD, and IOCP on Windows. Task-local failures unwind into the scheduler so a
sibling combinator can report a task panic without exiting the process early. A task that has run a whole time slice on its thread while
other tasks wait for one gives its thread to them at its next check, a loop
iteration or a call of a function that can call itself, and continues later,
so busy tasks cannot hold a runnable task back beyond a bounded number of
slices.

### Deadlock stance

Jet guarantees deadlock-free lock acquisition for one narrow path: a
`#Transact` commit collects its touched `Shared<T>` values and acquires write
locks in stable address order. Plain shared access that reads a second shared
value uses the same ordered commit engine, so it does not nest locks in an
arbitrary order.

Jet does not guarantee deadlock freedom for arbitrary structured-concurrency
programs. Tasks, groups, join duties, and channels specify ownership,
lifetime, and wait behavior; they do not prove progress. A deadline or
cancellation can bound a wait; neither makes a deadlock successful.

The runtime stops the wait cycles it can see. A task
that blocks with no deadline outside a shield records what it waits for: a
joined task, the task holding the edit permit of a `Shared<T>` it reads or
edits, or every task holding a `Sender` of the empty channel it receives
from. When the last task of a cycle of such waits blocks, every task in the
cycle fails as a panicking task fails: its join returns `.Panicked` with one
report, and its scope unwinds. Tasks outside the cycle run on. A task's
report names each task, its wait and its line:

```text
deadlock: tasks wait on each other
  task 3  waits to join task 4  pair.jet:22
  task 4  waits to receive from a channel only task 3 and task 5 send on  pair.jet:11
  task 5  waits to receive from a channel only task 3 and task 4 send on  pair.jet:11
```

If the main task is in the cycle, the program stops with the registered
`Jet.Deadlock` report (E3006, exit 70). Its `-->` line is where the main task
waits in its own code, never the Core wait it blocked in, and the cycle's
task lines follow, then the report's Why, Fix and More lines:

```text
Stop: Jet.Deadlock: Tasks wait on each other
  --> main.jet:18
  task 1 (main)  waits to join task 2  main.jet:18
  task 2  waits to edit a Shared value task 1 holds  main.jet:10
```

When the main task is in the cycle under `jet run --observe`, its stop
writes the typed dump that every observed stop writes. The cycle's other
tasks wait where they waited until the dump is written, so `jet debug` shows
every task of the cycle with its frames and typed locals. A `Task` shows as
its task and a `Sender` or `Receiver` as its channel. A run without
observation prints the report and writes no dump. Case:
[`Tests/Cases/Debug/deadlock_dump_holds_every_task.case`](../../Tests/Cases/Debug/deadlock_dump_holds_every_task.case).

The runtime counts which task holds each `Sender`: where it is made, cloned,
dropped and moved into a task. A receive names no holder, so a cycle through
it still hangs, once a `Sender` may have left its task another way: in a sent
value, in a capture of a closure that outlives the call or of a task that
borrows it, or in a `Shared<T>` that may hold one. Waits on read permits, on
writers queued ahead, on a full channel, in a `select` and on a `Condition`
are not part of a cycle either, nor is the wait of a canceled task, which its
cancel ends: joining a task after `cancel()` while it receives from a
channel only the joiner sends on is no cycle.

A deadlock that only some task orders reach is found by testing, not by the
runtime's cycle check: `#Test("name", reruns: N)` runs a unit test in up to N
orders of its tasks' turns (see [Tests](Reference/formatting-and-tests.md)).
When every task the test follows is blocked, that rerun fails with a report
that names, for each task, the `Shared` values it holds and what it waits
for, then the order number that replays it:

```text
deadlock in rerun 2 of 100, seed 1
task 1 waits for task 2   cross.jet:22
task 2 holds Shared value 1, waits for Shared value 2   cross.jet:12
task 3 holds Shared value 2, waits for Shared value 1   cross.jet:12
order number (seed): 1
```

A rerun that takes more than 100000 turns is reported as a suspected
livelock the same way.

See [channel buffering](#bounded-buffering-law) and
[concurrency boundary safety](architecture.md#concurrency-and-reactive-boundaries).

## Core library

The [core-library reference](Reference/core-library.md) is the complete
user-facing module and signature index. Compiler-known `core.*` namespaces
cover file, terminal, environment, process, math, random, time, arguments,
numeric, and encoding operations. `core.encoding` uses one `Dyn` value for
JSON, CSV, TOML, and YAML and supports `#Codable`. Every fallible call returns
`T E!`; pass it up with `!` or `!(text)`, or recover it with `!!` or a pattern test. Importing
a core namespace does not by itself emit every helper: code generation keeps
the helpers a program calls.

Core surface diagnostics and examples are exercised by the `Tests/UI/core_*`
fixtures.

### `Bytes`

`Bytes` is a growable byte builder with one read cursor. End of input is
`position == len`.

```jet
buffer: Bytes.with_capacity(128)
buffer.write([65, 66])
print(buffer.string())
```

Its constructors and methods are the `Bytes` rows of the builtin registries,
[`BuiltinStatics.jet`](../../Compiler/JetFoundation/Source/Registry/BuiltinStatics.jet)
and [`BuiltinMethods.jet`](../../Compiler/JetFoundation/Source/Registry/BuiltinMethods.jet).
String-like operations decode UTF-8 lossily and then use String behavior.

Consuming typed reads remain on `Reader` (core.term's cursor, which
`Reader.over` makes); terminal output remains on the `core.term` writer.
`Bytes` does not introduce a second reader or writer hierarchy. See
`Examples/Systems/Bytes.jet`.

### `core.math`

`core.math` supplies floating-point and whole-number helpers: the base libm
family, inverse hyperbolics and accurate near-zero forms, classification and
neighbor operations, decomposition pairs such as `sin_cos` and `frexp`,
special functions, checked/saturating/wrapping integer families, and exact
ratios. Exact ratio values expose numerator, denominator, string, float, zero,
and arithmetic operations.

The base libm family's transcendental functions (trigonometric, inverse
trigonometric, hyperbolic, inverse hyperbolic, exponential and logarithmic
functions, `cbrt`, `hypot` and Float `pow`) are correctly rounded Jet source in
Core, so each result has the same bits on every build level and on the web.
The runtime computes only the exactly rounded `floor`, `ceil`, `trunc`,
`round`, `fmod`, `fma` and `sqrt`, in Jet ported from musl 1.2.5, and imports
no C math symbol.

`round` returns the nearest integer with an exact half away from zero
(`-2.5` becomes `-3`, and `2.5` becomes `3`). For `min` and `max`, one NaN
operand yields the non-NaN operand; two NaN operands yield NaN. Examples are
`Examples/Math/MathAudit.jet`, `more_math.jet`, and `fraction.jet`.

### `core.sys` and process boundaries

System facts and process identity live in `core.sys`; environment variables and
cwd/home are also `core.sys`. Subprocess execution and exit status live in
`core.process`. Reading system facts, a process's IDs, CPU policy and time, and
the user and group databases needs no gate. POSIX process and session control
(forking, changing user, group, session, or scheduling, signals, waiting, pipes,
and the wall clock) requires an audited `#Unsafe("...")` region and a host-OS
target gate. [`Core/Sys/Sys.jet`](../../Core/Sys/Sys.jet) declares each
operation with its effect row.

These helpers do not emulate POSIX semantics on Windows. Examples are
`Examples/Systems/Process/OSFacts.jet` and `os_process_control.jet`.

### Other core contracts

`core.compress.gzip` and `core.compress.zstd` are the byte-stream codec homes;
`core.archive` owns ZIP and tar container operations and does not re-export a
codec.

Core source boundaries preserve their ownership and failure contracts:
HTTP response construction moves each selected `Body` and `Headers` owner
once, without flattening streaming bodies. Cryptographic
envelopes reuse the private fixed-limb primitives without exposing new expert
exports, and data value serialization sorts owned object entries without a
closure that consumes the object it must subsequently render.

`Query<T>` is the typed carrier for ordinary list results, checked readers, and
checked SQL. `data.query(rows)` and the SQL form produce the same carrier;
`collect` materializes an ordinary `[T]`. Query operations retain typed
callbacks and plan order. `inner_join` preserves duplicate-key multiplicity;
`left_join` preserves every left row and uses `R?`; `group_by` produces one
`Group<K, V>` per key, in ascending key order, so `K` must be Comparable.
`DataStream<T>` is one-shot and fallible, and `DataLoader<T>` is
stateful and typed. There is no public `Table<T>`, `Series<T>`, `LazyFrame<T>`,
or `DataGroup` carrier.

## Foreign-function interfaces

### One model for foreign boundaries

A project binder mounts a language root and library name as `<language>.<lib>`.
Generated Jet modules and their provenance live below
`.jet/bindings/<language>/`; generated Jet is ordinary source and can be
inspected. Import a whole library or a member list with
`use alias: <lang>.<lib>` or `use <lang>.[lib, other]`. A generated
descriptor records the ABI
contract, ownership/layout rules, callback and error model, effect leaf,
provider, cache suffix, and capability set. Every generated artifact carries
the `jet-ffi-descriptor-v1` stamp, and a stale stamp is rejected before a
foreign call. Foreign-interface routing and cache validation read the same
descriptor table.

A binder is not an unchecked symbol lookup. It must reject an unsupported
signature before emitting a callable surface, record the declaration and tool
identities, and keep foreign diagnostics behind Jet's boundary error (usually
E3208). Generated scalar sidecars use content-addressed bridge identities that
include the descriptor, source bytes, worker, runtime, native toolchain, target,
and function list. An input or toolchain change therefore selects a new
artifact rather than silently reusing an old archive.

### Inline native functions

The inline tier accepts `#FFI(c)`, `#FFI(cpp)`, and `#FFI(asm)` functions whose
body is exactly one triple-quoted raw foreign-source string. The Jet signature
is the checked ABI contract. C, C++, and assembly require an enclosing
`#Unsafe("reason")` gate; assembly also requires `use core.mem`. The checker
validates scalar signatures, named operands, the `; -> return` anchor, clobbers,
and the selected target before lowering. On x86-64, every instruction must name
a mnemonic Jet's template assembler encodes; any other mnemonic is E3221 at
that line. Native code is linked by the native build path. Compile-time code
links no foreign functions, so a raw body never runs at compile time. See
[`Examples/Interop/FFI/InlineC.jet`](../../Examples/Interop/FFI/InlineC.jet)
and [`Examples/LowLevel/InlineAsm.jet`](../../Examples/LowLevel/InlineAsm.jet).

### Rust declarations

Rust functions are declared inside a foreign module,
`#Import rust.<crate>: module { ... }`, and called through a module alias
(`use <alias>: rust.<crate>`). Each entry has a normal Jet signature and
`= "rust::path"`. A non-`std` / non-`core` crate pins its exact version in the
package manifest (`deps: { <crate>: rust@"<crate>@<version>" }`, or in an
inline `package:` block for single-file programs); a missing or unpinned
version is E0701, while `#Import rust.std: module` needs no extra dependency.
Every call into `#Import rust.<crate>: module` records `FFI("<crate>")`,
matching the library-scoped grant model used for C modules. By-value boundary
types include scalars, `String`, `Char`, lists/maps/options/results built from
allowed types, and structs or enums whose fields obey the same rule. Write and
ownership access parameters use the `^` and `^^` conventions; a raw foreign
call that carries one requires an audited `#Unsafe` boundary (E0702).

A returned resource closes through an `impl Close` on its handle type, whose
`close: fn(^^self)` consumes the handle, so `close(handle)` owns one
release. When a dependency is needed, `jet run`, `jet build` and `jet test` build
a hidden cargo bridge on every compile, under `~/.cache/jet/ffi/` or the
directory selected by `JET_FFI_CACHE_DIR`, whose Cargo target directory, shared
between bridges, builds their dependencies incrementally; it does not add a
manifest to the user's project. `jet check` type-checks the bridge with
`cargo check` in a private workspace and publishes nothing. Missing cargo is E0703, a
fetch/build failure is E0704, and an invalid foreign path or signature is E0705.
A panic at the foreign boundary becomes the shared runtime report. The worked
surface is [`Examples/Interop/FFI/FFI.jet`](../../Examples/Interop/FFI/FFI.jet);
Rust FFI integration assertions live in [`Tests/Cases/FFIRust/`](../../Tests/Cases/FFIRust/).
The descriptor table records the namespaced `c.*`, `rust.*`, and `swift.*`
bridge roots under `#Import <lang>.<lib>: module`.

### C ABI

A header import, `use m: "<lib>.h"`, is bound in memory on every compile
from the header as it is then; the compile neither reads nor writes a binding
file for it, so nothing an earlier compile produced is reused.
`jet inspect bind <header.h> [--pkg <lib>] [--overlay <path>] [--link <lib>] [-o <out.jet>]`
runs the same bind and writes it out, to `.jet/bindings/c/<lib>.jet` by
default, where a headerless `use m: c.<lib>` reads it as an explicit binding.
The generated module is marked
`#Bindgen c.<lib>.__bindgen__: module`. A source overlay uses
`#Import c.<lib>: module { ... }`; the effective module is the generated
binding union, with the overlay winning an incompatible redeclaration. A
header declaration that the generator cannot map is skipped and reported,
not guessed. E3208 means the header cannot be read or contains no bindable
prototype; write an explicit overlay for a declaration outside the generated
subset.
Foreign-module head markers belong to that module's declaration and are parsed
before ordinary item or file-rule replay; they are not unattached file rules.

`#Bindgen` is compiler-generated and legal only in
`.jet/bindings/c/<lib>.jet`; a user overlay uses `#Import c.<lib>: module`.
The reserved `__bindgen__` path is E3206. A second C `use` form for the same
library is E3204; an incompatible overlay is E3205, and handwritten
`#Bindgen` is E3207.

A C call records `FFI("<lib>")`, the `FFI` root scoped to the library key the
call enters: `#Import c.z: module` and the bindings a `z: c@…` dependency
generates both name `z`. When no binding descriptor owns the declaration's
effect row (a written `#Import c.<lib>: module` with no `c@` dependency
descriptor), the checker cannot see what the C body does, so the call also
reaches every effect: written ceilings (E0740) and `deny` rows (E0749) apply
to it, and C `system` under `deny: [Exec]` is refused at check time. A package
`authority: { allow: […] }` row holds such a call by a library grant,
`FFI("<lib>")`, the explicit opt-in to that library's code doing anything,
or by the bare `FFI` root: a row without one is E0749 naming
`FFI("<lib>")`. A library grant covers its own library only, so
`allow: [IO, FFI("c")]` refuses a call into `m`; `deny: [FFI("c")]`
refuses calls into `c` under a broad grant. The key belongs to the package
that writes it: a root's `FFI("c")` lends a dependency nothing, and a
dependency's library calls are granted by its `authority.grants` line, such as
`grants: { "helper": [FFI("c")] }`, or by a bare `FFI` grant (E1220
otherwise). An inline `#FFI(c)` body enters no library and records the bare
`FFI`, which only a bare `FFI` grant covers. Because `FFI` is a kind of
`Unsafe`, `deny: [Unsafe]` or a `!Unsafe` cap refuses every C call as well.
A call whose descriptor declares its row is held to that row, and a library
grant covers neither another library nor a Jet-side effect. Core's own C
bindings are toolchain code whose public functions declare their rows.

A C declaration binds by-value scalars, `String`, `Char`, and C-layout
aggregates. Lists, maps, tuples, options, results, and other Jet aggregates
are E3203 at this boundary. A pointer result, of a C import or an
`#Export(c)` function, is E3202 at the declaration: its receiver could not
know the storage's owner, size or lifetime. The caller owns the storage
instead, through the status-plus-out
pattern, the deliberate exception: a pointer parameter is allowed only when
its pointee is C-safe, the wrapper is marked as requiring an audited unsafe
call, and the caller creates and initializes the slot through `core.mem`,
checks the returned status, and reads the slot only when the ABI promises it
was initialized. Raw pointer work still requires `use core.mem` and
`#Unsafe("reason")`.

A `String` argument crosses to C as a NUL-terminated pointer that is valid
for the call only; C must not keep it. A text of up to 22 bytes held in the
String, or a range whose buffer has a free byte right after it (no other copy
has grown past it), lends its own bytes with that byte as the terminator;
any other text crosses as a copy freed after the call. A text containing a
NUL byte stops the call.

A C `String` return must be non-null, NUL-terminated, and valid UTF-8. Jet
copies it immediately and never frees the C pointer. Owned buffers, nullable
strings, other encodings, and library-specific free functions remain raw until
a user-written audited wrapper supplies their ownership contract. C library
linking uses the last `<lib>` segment as its key. A `c@system` dependency uses
pkg-config with a bare `-l` fallback; a `c@"path"` dependency supplies local
include/library/link information. Otherwise pkg-config is queried and E3201
reports a missing link identity. Link flags are resolved at build time.

The end-to-end C binding checks are in
[`Tests/Cases/Cffi/`](../../Tests/Cases/Cffi/).

### C++ ABI

`jet inspect bind cpp <header.hpp> --target <triple> --clang <absolute-path> --ar <absolute-path> [--pkg <lib>] [--namespace <name>] [--instantiate <qualified=type:jet-name>] [-I <dir>] [-L <dir>] [-l <lib>] [-o <out.jet>]`
uses a clang AST and a content-addressed C-ABI shim. The target, clang path,
and archiver path are required and absolute. Namespace selection is explicit;
public scalar classes become owned opaque handles, exceptions become checked
`T CppError!` results, and pure named callbacks retain a checked C ABI. Template
instantiations are emitted only for explicit `--instantiate` requests. Include
paths, library paths, and link libraries are part of binding provenance and are
reused at final link. Unsupported layouts or callbacks fail binding rather than
being approximated.

### Python

**Binds.** `jet inspect bind py <script.py> [--pkg <lib>] [-o <out.jet>]`
accepts top-level functions whose parameters and result use the scalar
annotations `int`, `float`, or `bool`. Defaults, variadic parameters, async
functions, malformed signatures, and other annotations are rejected with the
binder error E3208.

**Boundary.** The generated `.jet/bindings/py/<lib>.jet` wrapper, supervised
worker, C archive, and provenance record form one checked scalar surface. The
generated binding declares `#Effect(parent: FFI)` on `FFI: trait {}` and
launders worker failures into `PythonError`: each wrapper carries `-[FFI]>` and
returns `<T> PythonError!`. Callers write `python.FFI` once (or
`python.FFI("<lib>")` to scope an admission grant to one library); because
`FFI` is a child of `Unsafe` in the provider tree, `python.FFI` implies `Unsafe`
and denying `Unsafe` (`!Unsafe` or `-[!Unsafe]>`) rejects Python calls. Worker
stdout/stderr, exception text, tracebacks, command strings, and raw symbols do
not cross into Jet. Non-finite values and malformed worker results fail closed.
Python package installation remains the PyPI provider's responsibility; the
binder consumes the provisioned `python3` and records its identity.

**Evidence.** The scalar archive is under
`.jet/bindings/py/.bridges/<identity>/`, with a stable `lib<abi>.a` projection.
The identity includes the descriptor, source and worker bytes, runtime,
native toolchain, and typed function list. The source fixture is
[`Examples/Interop/Languages/Python`](../../Examples/Interop/Languages/Python); the generated
surface and effect spelling are asserted in [`Tests/Cases/FFIPython`](../../Tests/Cases/FFIPython/).

### JavaScript and TypeScript

**Binds.** `jet inspect bind js <module.d.ts> --runtime <module.js> [--pkg <lib>] [-o <out.jet>]`
uses the declaration file as the ABI source and checks the runtime module with
Node. Exported declarations may use only `number`, `bigint`, and `boolean`
parameters and results. Optional, default, rest, dynamic, callback, and
asynchronous result shapes are rejected instead of being guessed.

**Boundary.** The generated wrapper uses scalar conversion and a supervised
Node worker for the bind-time/native sidecar. It rejects non-finite numbers,
wrong scalar results, missing exports, and an async result where the declaration
promises a scalar. The same `<lang>.<lib>` surface is target-dispatched: web
builds use the browser JavaScript engine, while native builds use the native
JS-on-WASM host. Npm realization remains provider work.

**Evidence.** The cache stores `<lib>.jet` and declaration provenance below
`.jet/bindings/js/`, including the runtime and declaration identities. The
language descriptor supplies the `FFI` effect root and the target capability
row.

### Go

**Binds.** `jet inspect bind go <source.go> [--pkg <lib>] [-o <out.jet>]`
selects cgo `//export Name` functions whose parameters and optional result are
`int64`, `float64`, or `uintptr`. The provisioned compiler builds a
`-buildmode=c-archive` archive and writes a typed `go.<lib>` cache.

**Boundary.** Calls execute in-process through the C archive; the Go runtime is
part of the native program, not a sidecar. `uintptr` is a private, move-only
`go.<lib>.Handle`; passing it to a foreign function consumes the handle so a
released `runtime/cgo.Handle` cannot be reused. Handles require a 64-bit host
ABI. Generated calls carry `FFI`; unsupported signatures and tool failures
are rejected or laundered through E3208. Compilation has a 60-second deadline
and bounded diagnostics.

**Evidence.** Use [`Examples/Interop/Polyglot/PolyglotGo`](../../Examples/Interop/Polyglot/PolyglotGo)
for the archive, handle, and close path.

### Fortran ISO C binding

**Binds.** `jet inspect bind fortran <source.f90> [--pkg <lib>] [-o <out.jet>]`
selects explicit `bind(C, name="...")` functions. Scalar
`integer(c_int64_t)` and `real(c_double)` inputs require `value`. Fixed-shape
input arrays use `intent(in)` and map to flat `[Int]` or `[Float]` values.

**Boundary.** The generated wrapper records every array extent and rejects a
list whose length differs from the declared shape before passing its pointer
through the private C ABI. The order is Fortran column-major order. Unsupported
shapes and gfortran failures use E3208, and calls carry `FFI`.

**Evidence.** The checked matrix fixture is
[`Examples/Interop/Polyglot/PolyglotFortran`](../../Examples/Interop/Polyglot/PolyglotFortran).

### COBOL and copybooks

**Binds.** `jet inspect bind cobol <program.cob> --copybook <record.cpy> [--pkg <lib>] [-o <out.jet>]`
compiles one GnuCOBOL linkage program. The copybook subset is one level-01
record with level-05 fixed text, `COMP-5` integers, and `COMP-3` packed
decimals. The binder records offsets and widths and emits an editable
`#Codable` Jet record.

**Boundary.** `COMP-3` maps to `Decimal`, never `Float`; the C bridge accepts
packed decimal values as scaled minor-unit `Int` values. It initializes libcob
once and calls the exported `int PROGRAM(cob_u8_t*)` entry in-process. Range
and foreign-program failures become `CobolError`, and calls carry
`-[FFI]>`. Undefined-link checks, the descriptor, source/copybook
hashes, runtime, and archive hash are recorded in `.provenance`. Unknown
layouts and ABI-proof failures use E3208; bridge tools have 60-second and
64-KiB bounds.

**Evidence.** The payroll fixture is
[`Examples/Interop/Languages/Cobol`](../../Examples/Interop/Languages/Cobol).

### Java and the JVM

**Binds.** `jet inspect bind java <source.java> [--pkg <lib>] [-o <out.jet>]`
compiles the source and discovers public descriptors with `javap -s`. One
constructor and non-overloaded methods using `long` and `double` form the
supported surface.

**Boundary.** A generated JNI bridge links the provisioned `libjvm`, starts one
JVM lazily in the Jet process, attaches calling threads, and destroys the JVM
at process teardown. Java objects are opaque `java.<lib>.Handle` values in a
bounded 1,024-slot global-reference table. Calls borrow a handle;
`close(handle)` consumes it and releases the global reference. Constructors
and value-returning methods return `JavaError.Exception` on a Java exception;
Java stack text and foreign frames remain inside the bridge. Calls carry
`FFI`, and javac/javap/cc/ar are bounded to 60 seconds with 64-KiB
capture.

**Evidence.** Provenance joins the source, reflected bytecode surface, class
cache, and schema. See
[`Examples/Interop/Polyglot/PolyglotJava`](../../Examples/Interop/Polyglot/PolyglotJava).

### .NET

**Binds.** `jet inspect bind cs <source.cs> [--pkg <lib>] [-o <out.jet>]`
compiles with the provisioned .NET 8 SDK and uses reflection. One public class,
one constructor, and non-overloaded `long`/`double` methods project into a
typed `cs.<lib>` module.

**Boundary.** The native archive embeds CoreCLR through `hostfxr` and
`load_assembly_and_get_function_pointer`; managed entry points use
`[UnmanagedCallersOnly]`. No worker or file protocol participates in calls.
Instances are opaque move-only handles in a 1,024-slot generation-checked
`GCHandle` table. `close(handle)` releases the managed root. Exhaustion,
managed exceptions, and invalid/stale handles become `DotNetError.ResourceLimit`,
`DotNetError.Exception`, and `DotNetError.InvalidHandle`; foreign exception
text does not cross. Calls carry `FFI`, with 60-second tool deadlines
and 64-KiB diagnostics.

**Evidence.** Provenance binds the source, reflected surface, hostfxr identity,
and schema. See
[`Examples/Interop/Polyglot/PolyglotDotNet`](../../Examples/Interop/Polyglot/PolyglotDotNet).

### Tcl

**Binds.** `jet inspect bind tcl <script.tcl> [--pkg <lib>] [-o <out.jet>]`
compiles a standard-only C bridge against the provisioned Tcl headers and
runtime. `open()` creates an in-process interpreter and evaluates the script
once; `eval`, `eval_int`, and `eval_float` share that session. `eval_once` uses
a fresh interpreter for one call.

**Boundary.** `Session` is opaque and thread-affine. A bounded 64-slot table owns
interpreters; `close(session)` consumes the Jet handle, and process teardown
cleans remaining interpreters before Tcl finalization. String results are
copied through a 64-KiB boundary and reject embedded NUL and oversized values.
Typed Tcl parsing supplies integer and float entrypoints. Tcl failures become
`TclError.Eval`; raw Tcl result text and frames stay inside the bridge. Calls
carry `FFI`. Evaluation is synchronous: this surface makes no
cancellation claim for a long-running command.

**Evidence.** Binding tools use a 60-second deadline and 64-KiB capture; source,
runtime, and schema are hashed in provenance. See
[`Examples/Interop/Polyglot/PolyglotTcl`](../../Examples/Interop/Polyglot/PolyglotTcl).

### Lua

**Binds.** `jet inspect bind lua <script.lua> [--pkg <lib>] [-o <out.jet>]`
discovers direct top-level `function name(input)` declarations without running
the script and compiles against provisioned Lua 5.4. Each `open()` owns an
independent in-process `lua_State`; the script runs once for session
initialization and its mutable state persists within that session.

**Boundary.** Generated functions use `Dyn`; sibling
`<name>_typed<T>` adapters require `T: [Encode, Decode]` and validate the
decoded result. Null, booleans, integers, floats, strings, lists, and
string-keyed maps retain their data meaning. Cycles, unsupported keys/values,
depth over 64, and input/output at least 1 MiB fail at the boundary. Lua
failures become closed `LuaError` variants and do not expose stack text.
`<name>_view(session, deadline_ms)` can pin a returned table in the session;
`TableView` reads and writes the live table without JSON serialization and
`close` releases its registry reference. Session close invalidates stale views
with `LuaError.NotRunning`.

**Evidence.** VM hooks enforce call deadlines and observe cancellation without
destroying a healthy session. A generation-tagged 32-slot state table owns
sessions; tools have 60-second and 64-KiB bounds, and provenance joins source,
runtime, and schema. LuaRocks realization remains provider work. See
[`Examples/Interop/Languages/Lua`](../../Examples/Interop/Languages/Lua).

### Ada

**Binds.** `jet inspect bind ada <package.ads> [--pkg <lib>] [-o <out.jet>]`
reads exported functions from an Ada package specification and compiles its
sibling body with GNAT. Supported Ada exports use `Export`, `Convention => C`, and
`External_Name`; scalar arguments and results use
`Interfaces.C.long_long`/`Long_Long_Integer` or
`Interfaces.C.double`/`Long_Float`.

**Boundary.** A scalar subtype with `range LOW .. HIGH` becomes a pre-call check;
an out-of-range value returns `AdaError.Constraint` before the export runs.
GNAT elaboration runs once and finalization runs at process exit. Calls carry
`FFI`; GNAT, binder, C compiler, and archiver tools have 60-second and
64-KiB bounds, and missing or non-absolute runtime identity is rejected.

**Evidence.** Provenance hashes the specification, body, GNAT identity, and
schema. `jet import ada <dir>` preserves the Ada sources and emits an editable
binder stub with JT0101 for unsupported semantics; it does not translate
ranges, exceptions, tasking, representation clauses, or ownership. The native
fixture is [`Examples/Interop/Polyglot/PolyglotAda`](../../Examples/Interop/Polyglot/PolyglotAda).

### Object Pascal

**Binds.** `jet inspect bind pascal <library.pas> [--pkg <lib>] [-o <out.jet>]`
compiles FreePascal `cdecl` exports. `Int64` and `Double` cross as Jet `Int`
and `Float`. A declared class uses exported `<class>_new`, pointer-first scalar
methods, and `<class>_free` wrappers. `jet import pascal <dir>` preserves the
source and emits a binder stub with JT0101 rather than inventing class or
ownership semantics.

**Boundary.** Class pointers never reach Jet. The C bridge owns them in a
bounded 64-slot table and returns opaque move-only identities;
`<class>_close(handle)` consumes one identity. Stale or double close fails
before the Pascal destructor runs, and process teardown destroys remaining
objects before runtime finalization. Calls carry `FFI`; compiler and
archiver tools have 60-second and 64-KiB bounds, and native links pin the
Pascal runtime search path.

**Evidence.** See [`Examples/Interop/Polyglot/PolyglotPascal`](../../Examples/Interop/Polyglot/PolyglotPascal).

### Dart and Flutter

**Binds.** `jet inspect bind dart <contract.dart> --jet <compute.jet> [--pkg <lib>] [-o <out.jet>]`
builds one bidirectional, in-process FFI surface. The generated
`<lib>_host.dart` loads the native Jet compute library with `dart:ffi`,
initializes `dart_api_dl` from `NativeApi.initializeApiDLData`, and registers
isolate-local callbacks. The Dart or Flutter application owns the isolate; no
helper process, shell, environment transport, or file protocol participates in
a call.

**Boundary.** `shutdownJetDart()` unregisters every native callback before
closing pinned `NativeCallable` values. Callback functions are top-level
`@pragma('vm:entry-point')` functions with positional `int`/`double` inputs and
an `int`/`double` result. Optional, named, generic, object, string, async, and
overloaded shapes are rejected. Generated wrappers return
`DartError.NotInitialized` before API-DL initialization and
`DartError.CallbackUnavailable` before registration. Calls carry `FFI`
and are synchronous and isolate-thread-affine.

**Evidence.** Flutter deploys the generated host and platform library through
ordinary native-library packaging; Jet does not embed or launch a Flutter
engine. SDK, C, archiver, and native compilation are bounded to 60 seconds and
64-KiB capture, with E3208 for tool failures. See
[`Examples/Interop/Polyglot/PolyglotDart`](../../Examples/Interop/Polyglot/PolyglotDart).

### PowerShell

**Binds.** `jet inspect bind pwsh <script.ps1> [--pkg <lib>] [-o <out.jet>]`
parses named functions with PowerShell 7, maps the conventional `-` separator
to `_` in Jet names, and writes a typed cache. `open()` starts one supervised
`pwsh` worker, waits for its startup handshake, and loads the script once. The
worker accepts only binder-approved function identities; Jet never sends source
or an arbitrary command string. The shipped supervisor is POSIX-only.

**Boundary.** Each call accepts and returns one `Dyn` through a
length-framed structured JSON protocol. Objects, lists, integers, floats,
booleans, text, and null retain their data meaning. Requests and responses are
capped at 1 MiB and depth 64. Exceptions become
`PowerShellError.CommandFailed`; error records, paths, stderr, and stack traces
remain in the worker. Calls carry `FFI`.

**Evidence.** A call has a 1–300000 ms deadline. Expiry or cancellation kills
and reaps the complete process group and invalidates its generation-tagged
session; `close(session)` consumes the handle. At most 32 workers exist per
process. Binding-time tools have 60-second and 64-KiB bounds and E3208
laundered diagnostics. See
[`Examples/Interop/Languages/PowerShell`](../../Examples/Interop/Languages/PowerShell).

### Perl

**Binds.** `jet inspect bind perl <script.pl> [--pkg <lib>] [-o <out.jet>]`
uses compiler metadata to discover named main-package `sub` declarations without
running the top-level body. Foreign names project to Jet `snake_case`, while
the worker calls the exact Perl name. `open()` starts one supervised POSIX
worker, loads the script once, and retains package and lexical state. Generated
entries carry a fixed allowlist.

**Boundary.** Each entry accepts and returns one `Dyn` through Perl's core
`JSON::PP`. Requests and responses are length-framed and capped at 1 MiB;
stdout is not a result channel. Exceptions become
`PerlError.CommandFailed`; stderr, paths, stack traces, and exception text stay
inside the worker. Calls carry `FFI` and do not accept runtime source.

**Evidence.** Calls use a 1–300000 ms deadline. Timeout or cancellation kills
the process group; generation-tagged handles reject stale identities and
`close(session)` consumes a session. At most 32 workers exist. CPAN
realization is provider work. Binding tools have 60-second and 64-KiB bounds
and E3208 diagnostics. See
[`Examples/Interop/Languages/Perl`](../../Examples/Interop/Languages/Perl).

### Ruby

**Binds.** `jet inspect bind ruby <script.rb> [--pkg <lib>] [-o <out.jet>]`
uses Ruby's `Ripper` parser to find direct top-level methods without executing
the file. A bindable method has one required positional argument and a
Jet-compatible name. The generated allowlist fixes the callable identity;
source and arbitrary commands never cross the API.

**Boundary.** `open()` starts one supervised worker and loads the script once,
retaining its state. Methods accept and return `Dyn` through Ruby's
standard JSON library. Length-framed messages are capped at 1 MiB and stdout
is not the result channel. Ruby exceptions become
`RubyError.CommandFailed`; exception text, traces, stderr, and paths stay
inside the worker. Calls carry `FFI`.

**Evidence.** Timeout and cancellation use a 1–300000 ms deadline and kill the
process group; `close(session)` consumes a generation-tagged session, with at
most 32 workers. Compiler and archive tools have 60-second and 64-KiB bounds.
RubyGems installation remains provider work. See
[`Examples/Interop/Languages/Ruby`](../../Examples/Interop/Languages/Ruby).

### PHP

**Binds.** `jet inspect bind php <script.php> [--pkg <lib>] [-o <out.jet>]`
requires a POSIX supervisor, lints the script, and discovers top-level named
PHP functions. A bindable function takes exactly one required positional
argument by value; references, defaults, variadics, nested functions, and
unsupported generated names are rejected. The generated cache uses a native C
pool bridge.

**Boundary.** PHP calls accept and return one `Dyn` over a length-framed
JSON protocol. The pool has four workers per pool and eight generation-tagged
pool slots. A worker allowlist fixes the function identity; stdout is not the
result channel. `PhpError` distinguishes not-running, timeout, cancellation,
protocol, command, and resource-limit failures. Calls carry `FFI` and do
not expose PHP exception text or source paths.

**Evidence.** Worker frames and responses are capped at 1 MiB. A call deadline
or cancellation replaces the affected workers; `close(pool)` consumes the
pool handle. Binding lint, C compilation, and archiving use bounded diagnostics
and the descriptor/provenance record. See
[`Examples/Interop/Languages/PHP`](../../Examples/Interop/Languages/PHP).

### R

**Binds.** `jet inspect bind r <script.R> [--pkg <lib>] [-o <out.jet>]`
parses the script without running its top-level body and binds direct named
functions with one required argument. `open()` starts a supervised worker,
loads the script once, and retains its state. A normal function round-trips
`Dyn`; `<name>_table<T>` maps ordinary `[T]` rows to a data frame and back
through the same framed channel.

**Boundary.** `<name>_plot` runs on an isolated SVG device and returns a
`String`. The bridge parses the XML structurally and emits deterministic
canonical XML. It rejects scripts, event handlers, `foreignObject`, external
references, active CSS, declarations, entities, malformed XML, and input or
output above 512 KiB. R failures and rejected SVG content become
`RError.CommandFailed`; calls carry `FFI`. Each worker receives a private
temporary directory, which is removed on success, failure, cancellation, and
close.

**Evidence.** Calls use a 1–300000 ms deadline, process-group cancellation,
generation-tagged handles, 1-MiB frames, and at most 32 workers. CRAN
realization remains provider work. See
[`Examples/Interop/Languages/R`](../../Examples/Interop/Languages/R).

### Octave

**Binds.** `jet inspect bind octave <script.m> [--pkg <lib>] [-o <out.jet>]`
requires a POSIX supervisor and `octave-cli` (or `octave`). It discovers
functions of the form `name = function(input)` with exactly one matrix input
and one matrix output. Multiple outputs, `varargin`, duplicate names, and
non-identifiers are rejected before a bridge is emitted.

**Boundary.** The generated `octave.<lib>` surface accepts a rank-two `Tensor`
and returns a rank-two `-[FFI, GPU]> Tensor OctaveError!`. The wire value
carries exact shape and column-major flat data. Jet checks rank, dimensions,
width, finiteness, and real numeric output; frames and responses are capped at
1 MiB. A generation-tagged 32-session supervisor enforces deadlines and
cancellation, and errors become `OctaveError` variants without foreign text.

**Evidence.** Provenance records the script, Octave identity, worker, JSON
transport, column-major order, rank-two shape, and session bound. Binding tools
use 60-second and 64-KiB capture. See
[`Examples/Interop/Languages/Octave`](../../Examples/Interop/Languages/Octave).

### Windows COM automation

**Binds.** `com.*` exists only on Windows. On another host, importing it or
running `jet inspect bind com` fails with E3260 before reading a type library or
looking for a cache. On Windows,
`jet inspect bind com <library.tlb> [--pkg <lib>] [-o <out.jet>]` reads a
file-backed type library; the registered form is
`--registered <guid> --major <n> --minor <n> [--lcid <n>]`.

**Boundary.** The inspector uses `ITypeLib` and `ITypeInfo` and rejects hidden,
restricted, out-parameter, or unrepresentable members. Primitive VARIANT types
become Jet scalars, BSTR becomes `String`, dispatch interfaces become
move-only opaque `Object` values, and VARIANT/SAFEARRAY values cross as bounded
`Dyn`. Dynamic name-based `IDispatch` is available only inside explicit
`#Unsafe`; generated safe calls use fixed DISPIDs. Each live object owns a
single-threaded apartment and a generation-tagged handle tied to its creating
thread. `close(object)` releases it and balances `CoUninitialize`; stale,
cross-thread, and double-close uses fail before invocation. HRESULT and
EXCEPINFO become `ComError` variants without vendor text. Calls carry
`FFI`; frames and Dyn depth are capped at 1 MiB and 64.

**Evidence.** Provenance hashes the extracted type-library schema and generated
surface. A released file-backed binding may omit the original `.tlb`, but when
the input remains available its bytes must match the recorded hash. See
[`Examples/Interop/Polyglot/PolyglotCOM`](../../Examples/Interop/Polyglot/PolyglotCOM).

### Data-schema binders

`jet inspect bind json|csv|sql|xml|proto <input> [--type <Type>] [-o <output>]`
reads a data schema or sample and writes ordinary Jet source. The output uses
one `#Codable` struct per record and adds `#Rename` when a wire key is not a
valid Jet name. The default destination is
`.jet/bindings/<sanitized-input-stem>.jet`; `-o` selects another path. The
binder does not import the file for the author: read it, commit it, and own it
as source, including any hand edits.

Each generated file begins with provenance containing the exact command, input
path, input `sha256`, format, and one `inference` line for every rule applied.
Command and path fields are escaped so a hostile file name cannot inject Jet
source. Regeneration is explicit. Writing the default destination with a
different recorded command is E2104, an unreadable input or unwritable output
is E2105, and an invalid schema or input with no record is E3208. The generic
binder implementation and CLI dispatch live in
[`Bindings.jet`](../../Compiler/JetCLI/Source/CLI/Bindings.jet) and
[`InspectB.jet`](../../Compiler/JetCLI/Source/CLI/InspectB.jet).

## Browser effects and web values

`core.web` is the server-rendered web application surface over `core.http`; its
`App`, pages, sessions, forms, and live records are Jet values. Browser-owned
operations carry the `Browser` effect and are lowered by the web target. The
source authority is [`Core/Web/Web.jet`](../../Core/Web/Web.jet), while the
browser test controller is [`Core/Browser/Browser.jet`](../../Core/Browser/Browser.jet).

### Browser events, values, and storage

Use `core.browser.host` and `core.browser.storage` for the checked browser
operations:

- `host.on(target, event, handler)` registers a DOM event handler. The handler
  receives `WebEvent`; a handler that does not need it can ignore the argument.
- `host.value(target) -> String` reads the selected input or element value.
- `core.browser.storage.local.get(key) -> String?` and
  `core.browser.storage.session.get(key) -> String?` read origin-local and
  tab-scoped storage. `set`, `remove`, and `clear` mutate the corresponding
  namespace, and `get_or` composes a missing key with a fallback.

For example, the browser conformance surface imports `host: core.browser.host`
and `core.browser.storage.local`, then uses
`host.on("#new-task", "input", handler)` and
`local.set("draft", host.value("#new-task"))`. The generated web
runtime uses `addEventListener`, DOM selection, `localStorage`, and
`sessionStorage`; native codegen provides inert checked routes for the browser
APIs. The round-trip is exercised by
[`Tests/Cases/WebBuild`](../../Tests/Cases/WebBuild).

### Web queries

A `WebQuery` has one explicit cache key. The key is the record identity; the
current Core query source does not make a separate public footprint parameter.
`query.load(key, data, url, loader)` creates an initial fresh query and calls
`loader` when `url` is nonempty. `query.new(key, seed)` creates a seeded query,
and `query.watch(key)` creates a stale entry with one watcher. Live bindings,
their subscriptions and invalidation belong to `app` (`app.live`,
`app.subscribe`, `app.invalidate`); a `WebQuery` is one client cache entry.

The lifecycle states are `Pending`, `Fresh`, `Stale`, `Fetching`, `Error`, and
`Offline`. Mutation states are `Idle`, `Pending`, `Success`, `Error`, and
`Settled`; network modes are `Online`, `Always`, and `OfflineFirst`. `get`,
`show`, `state`, `state_signal`, `mutation_state`, `mutation_signal`, and
`facts` read values and bounded lifecycle facts. `mark_stale(q)` marks a
query stale and advances its generation. `refresh(q)`, `queue(q, data)`, and
`retry(q, replay)` are fallible operations, and a failure of `replay` is
`retry`'s, unchanged; `cancel(q)` returns whether an in-flight operation was
canceled. `mutate` checks the key and optional
expected value, applies the mutation, and returns a `WebMutationState`; its
labeled `invalidations:` target keys are validated too, and a success that
names them is settled.

Keys are at most 256 bytes, payloads at most 1 MiB, and subscribers and
invalidation targets are bounded by the Core limit of 1,000,000. Reusing a key
with a different dependency footprint is a runtime contract error: a key must have one invalidation declaration. Offline mode reports
`WebQueryError.Offline` rather
than pretending that a mutation was durable. The offline-first runtime persists
queued payloads and invalidation targets under
`$JET_WEB_QUERY_QUEUE_PATH`, `$XDG_STATE_HOME/jet/web-query-queue.v1`, or
`$HOME/.local/state/jet/web-query-queue.v1`; it uses a temporary file and atomic
rename and reports a durability error when no usable state directory or queue
file is available. Query state and queue transitions are defined by
[`Core/Web/Query.jet`](../../Core/Web/Query.jet).

### Events and hooks

`use event: core.events` exposes typed compiler-known event values; it does
not add an event declaration syntax. `event.new<T>()` creates an infallible
synchronous `Event<T>`. `event.scope()` creates an owner for subscriptions;
`scope.cancel()` is idempotent, unsubscribes every owned listener, and makes
later subscriptions through that scope inactive. `scope.active_count()` counts
active subscriptions.

`Event<T>.on(scope, handler)`, `.once(scope, handler)`, and
`.on_priority(scope, priority, handler)` return a `Subscription`. Priority sorts
higher values first and registration order breaks ties. `once` deactivates its
subscription before invoking the handler. `emit(payload)` returns an
`EventTrace` with delivered, queued, dropped, and summary accessors.

Synchronous emission snapshots the active listeners at dispatch start, sorts by
priority and registration order, and dispatches that snapshot depth-first.
Unsubscribing before a listener's turn skips it; subscribing during delivery
affects a later or nested emission. A `once` listener cannot run twice through
reentrant emission. The beginner event path is infallible; typed failure
aggregation belongs to the asynchronous event surface.

`event.async_result<T, E>(policy, failures)` returns
`AsyncEvent<T, E> EventConfigError!`. Its policy has a positive queue capacity
and one overflow mode: `Block`, `DropNewest`, or `DropOldest`. Its failure
policy is `StopFirst`, `Collect`, `Log`, or `Ignore`. `on`, `once`, and
`on_priority` handlers may return unit or `Result<(), E>`; `emit_async` returns
a task whose `DispatchReport<E>` records acceptance, terminal state, delivered
handlers, failures, and ordered trace. `queued_count`, `running_count`, and
`blocked_count` expose bounded lifecycle facts. Close and scope cancellation
make queued, blocked, or running entries terminate with explicit states rather
than silently dropping the report.

`event.hook<T, R>(fallback)` creates an ordered intervention point. Its
`.run(payload, fallback)` returns the last active handler result, or the
call-site fallback when no handler is active. `event.decision_hook<T, E>(HookPolicy.FirstCancelElseTransform)`
creates a typed fold. Handlers return `HookDecision.Continue`,
`.Transform(value)`, `.Cancel`, or `.Fail(error)`; `run(payload)` returns
`HookOutcome.Continue(value)`, `.Cancel`, or `.Fail(error)`. Hooks use the same
scope, priority, and once rules as events.

```jet
use event: core.events

run: fn() {
    scope: event.scope()
    clicked: event.new<Int>()
    clicked.on(scope, fn(n) { print("clicked {n}") })
    clicked.once(scope, fn(n) { print("once {n}") })
    print(clicked.emit(1).summary())
    scope.cancel()
}
```

With `JET_OBSERVE=1`, the runtime publishes one bounded, payload-free sequence
for Event, AsyncEvent, and DecisionHook transitions. `jet inspect live` and a
Canvas session attached to the live Jet identity consume that validated source;
a source-call match alone is not a runtime observation. The observation writer
bounds event history and does not include channel values, task locals,
environment, or credentials. Observation is pay-for-use: a
program built without tasks, channels, live values or events links no writer,
so `JET_OBSERVE=1` publishes nothing for it; `jet run --observe` links the
writer into any program and runs it with `JET_OBSERVE=1`. A live value is
named by the identity of the module-level static it carries, `static:` and its
dotted module path and name (`static:app.counter`), the kind-prefix scheme of
the semantic index and `jet expand`; a snapshot with any other value id is
refused. The public API is
[`Core/Events/Events.jet`](../../Core/Events/Events.jet); the executable event
example has no running test yet.

## Terminal direct input

A `#Live { ... }` block enters unbuffered, no-echo terminal input for its body.
An RAII guard restores the terminal on normal return, `?` propagation, and panic
unwind. The marker itself does not require an import; `term.keys()` does.

```jet
use term: core.term

#Live {
    loop key in term.keys() {
        if key == Enter { return }
        print("got: {key}")
    }
}
```

`term.keys()` returns a `Receiver<Key>` that gives one whole key per receive,
in the order typed: keys typed or pasted together arrive one at a time, and an
arrow or function key arrives whole. Inside `#Live` each key arrives as it is
typed; outside it the terminal hands its input over a line at a time. From the
call on, a reader task owns standard input: it closes the receiver when the
input ends and stops at the next key once the receiver is gone. `Key` is the
enum [`Core/Term/Term.jet`](../../Core/Term/Term.jet) declares: printable
characters, the editing and arrow keys, function keys, Ctrl chords, and an
`Unknown` case for an unrecognized byte sequence. Pattern tests can bind
payloads with `==`, and enum literals may use the qualified form such as
`Key.Char('a')` or `Key.Enter`.

The standard streams answer whether they are terminals:
`term.stdin().is_terminal()`, `term.stdout().is_terminal()` and
`term.stderr().is_terminal()`.

A live block is impure: E3401 rejects it in a `-[]>` function. E3301 rejects it
for a target without an OS terminal device, and the interactive REPL rejects
it. The implementation uses inline `extern "C"` for POSIX termios and
`extern "system"` for the Windows console API; it does not require an external
crate.

## Terminal commands

`term.execute(commands...)` writes any number of `term.Command` values to the
terminal in one write, so a frame never shows half drawn. The commands cover
raw input (`EnableRawMode`, `DisableRawMode`, and `CaptureSignalKeys`, which
also makes Ctrl-C and Ctrl-Z arrive as keys), the alternate screen, mouse,
bracketed paste and focus reporting, line wrap, the cursor (show, hide, move,
save, shape), clearing, scrolling and a scroll region, colors as `TUIColor`
(`ANSI16`, `ANSI256`, `RGB`), the title, hyperlinks, the clipboard, kitty
images, synchronized updates, the bell, and `Bytes(bytes, undo)` for any other
sequence. Named payloads are built with braces:
`term.Command.MoveTo{col: 2, row: 1}`.

```jet
use term: core.term

term.execute(.EnterAlternateScreen, .EnableRawMode, .HideCursor, .Print("hello")) !! panic("{err}")
undone: term.restore() !! panic("{err}")
term.execute(...undone) !! panic("{err}")
```

Every lasting setting a command turns on (raw mode, the alternate screen, mouse
and paste reporting, a hidden cursor, a cursor shape, a scroll region, a title,
an undoable `Bytes`) goes into one process-wide ledger. Turning a setting on
twice keeps one entry, and turning off a setting that is off writes nothing.
`term.restore()` undoes the ledger, newest first, in one write and returns the
commands that turn the same settings back on. The ledger is also undone when
the program returns, exits, panics or stops, before any panic report is
written. When standard output is not a terminal, only `Print` and the text of
a `Link` are written, and raw mode is refused with an `IOError`.

## Typed program input and outputs

A program states its command input and its outputs as checked Jet values.
The `jet` command registry itself is described in
[Interactive and semantic tools](Reference/interactive-tools.md#command-registry).

### Typed entry signatures

A typed entry's resolved parameter type is its CLI specification; no separate
flag DSL is required. Plain `run: fn()` is the zero-input entry. A program opts
into typed input with one parameter whose type is a `#CLI` struct:

```jet
#CLI
ServeArgs: struct {
    #[Doc("port to listen on"), Arg(env: "PORT")] port: Int{3000},
    #Arg(short: "v") verbose: Bool,
    config: String?,
}

run: fn(args: ServeArgs) {
    print("127.0.0.1:{args.port} verbose={args.verbose} config={args.config ?? "default"}")
}
```

`#CLI` is a sibling derive of `#Codable`. `#Doc` on a struct describes the
program, on a field describes its option, and on a callable member describes
its command. Descriptions preserve embedded line breaks. `#Arg(flag_only:,
short:, env:, secret:, multiline:)` is the one command-input field marker. `#CLI(Standard)` additionally registers
`--verbose`/`-v`, `--quiet`/`-q`, `--color auto|always|never`, and `--version`.
Plain `#CLI` always registers `--help`.

`run` is the reserved program entry name. A typed `run: fn(args: T)` is an
explicit request for command input; a `main` function has no entry meaning.
Raw argument access remains explicit through `core.process.args()`. An
`Output.Executable` entry uses the same contract. There is no variadic typed
entry. An App-returning typed entry decodes the one argument, calls `run(args)`,
and serves the returned App; it does not change the CLI schema.

### Field mapping

Each supported `#CLI` field maps to exactly one long flag. Required scalar
fields also fill bare positional values in declaration order unless
`#Arg(flag_only: true)` opts that field out. Named input wins over a positional value. The supported
shapes are:

| Field shape | Named form | Bare form | Missing value |
| --- | --- | --- | --- |
| `Bool` | `--name` | none | `false` |
| `T?` for a supported scalar | `--name VALUE` | none | `None` |
| scalar with `{expr}` | `--name VALUE` | none | `expr` |
| required scalar with `#Arg(flag_only: true)` | `--name VALUE` | rejected | runtime `core.args` error |
| other supported scalar | `--name VALUE` | declaration-order positional | runtime `core.args` error |

Supported scalar types are `Int`, including inline ranges, `Float`, `Bool`,
`String`, and `Path`. A map, closure, list, or nested `#CLI` struct is E1305.
Field names convert underscores to dashes. Every field accepts its named form.
`#Arg(flag_only: true)` on a bool, optional, or defaulted field is E1309. Declaration order is
part of the command interface and is represented in the checked `CLISchema`.
A field named `help` collides with generated `--help` and is E1306.

`#Arg(short: "n")` adds `-n` to the long form and must be one unique ASCII
letter. `#Arg(env: "PORT")` is read only when command input is absent. The
precedence is command input, then environment, then field default. Invalid or
duplicate short names are E1318; `#Arg` outside a `#CLI` struct and
`env:` on a presence-only bool are E1319. Nested `#CLI` structs are deliberately not
supported in this contract; grouped prefix decoding would require its own
shape and diagnostics.

A parse that only lacks inputs (a missing required input, or a program with
commands run without one) asks for them on guided pages when a person can
answer (`core.term.guided_mode`): the command, then the root inputs and the
command's own that the command line left out, each starting at its
environment value or default and labeled with its `#Doc`. The answers become
command-line words for the same parse, so a guided run accepts exactly what
the command line would, and no command runs before the entry dispatches.
The generated `T.merge(parsed, settings)` reads those words too, so only the
inputs the printed `next time:` command line gives override `settings`.
`#Arg(secret: true)` shows a `String`, `Path`, `String?` or `Path?` field's
text masked and `#Arg(multiline: true)` lets it take line breaks; either on
another field is E1319. With no terminal, in CI, or with piped standard input
nothing is asked, and the missing input is the ordinary refusal.

### Program commands and Output

One `#CLI` program struct owns root flags. The same root flags are legal before
or after a command. Callable members are commands; a method receives a
read-only `self` containing parsed shared fields. A binding `name = function`
can bind an existing function whose first parameter is the program struct. The
member name is lowercased for the command word, and `#Doc` supplies its summary.
Callable members are behavior, not data: they are not serialized or exposed as
positional fields. A callable member on a `#Codable` struct is E1346. Invalid
bindings, parameters, mutable receivers, duplicate command words, and
root-command collisions use E1345, E1347, and E1344 as applicable. A program
with commands and no command token prints root help; an unknown command is an
error.

An `Output` is a closed sum with `Library`, `Executable`, `Service`, `Check`,
`Environment`, `Image`, `Bundle`, `System`, and `Fleet`. Every value has a
text `name:`. Executable, Service, and Check also have an `entry:` reference.
The reference follows normal scope, import, visibility, rename, and editor
navigation rules; it is never a string lookup and a lock cannot rescue a stale
reference:

```jet
CLI: Output.Executable{name: "todo", entry: launch}
API: Output.Service{name: "todo-api", entry: serve}
RELEASE: Output.Check{name: "release", entry: verify_release}

launch: fn() {}
serve: fn() {}
verify_release: fn() {}
```

An Executable takes zero or one supported typed CLI parameter; a Service or
Check takes no parameters. Each returns `Unit` or `Unit ?`. Sema resolves and
validates the reference before the IR is built and publishes its definition
and effect row to semantic tooling. Each `Output.Check` runs after the test
batch with fresh module state (after the test harness resets mutable module
globals, `Shared{…}` holders, and `#Memo` caches), verifying persisted outputs
such as files written by the tests rather than mutated in-memory globals.
With no explicit selection, a `run: fn` wins; otherwise one compatible
Executable is selected. Multiple candidates are E1321 with a sorted list.

Code generation and the hand-written `core.args` `ArgsSpec` builder, whose
schema may be assembled at run time, parse through the one `core.args`
parser; typed CLI is a checked layer on it, not a second implementation. A
builder command, and every command below it, inherits its parent's inputs.
Runtime bad-flag messages remain the `core.args` voice. Compile-time shape
diagnostics include E1305, E1306, E1308, E1309, and E1344–E1347.

## Inline package context

A single-entry `.jet` file may carry package context in one leading `package`
block:

```jet
package: {
    name: "inline-demo"
    version: "0.1.0"
}

helper: fn() -> String {
    "same package"
}

run: fn() {
    print(helper())
}
```

The block is structural context, not a second Package grammar. The loader
extracts its body bytes and spans and passes the body to the same
`PackageFacts` parser used for `package.jet`. The ordinary parser, formatter,
and LSP mask only those bytes, preserving offsets; they do not reimplement
Package fields. `priv(package) module` keeps package-scoped privacy.

Only one inline block may appear, and it must precede every other top-level
declaration. A byte-zero `#!/...` launch header may precede it. An
unbalanced block is E1362, a non-leading block is E1360, and a duplicate is
E1361. A balanced block's field errors are the diagnostics `package.jet`
reports for the same body (an `authority:` field error is E1221 at the
carrier file), never a generic wrapper. Coexistence with a project
`package.jet` is E1363. The file otherwise
has normal single-file package context and does not create a synthetic
manifest.

## Inline script dependencies

A manifest-less `.jet` script may begin with an inline dependency:

```jet ignore
// stats.jet
use textkit#1.4

run: fn() {
    print(textkit.wrap(input.join("\n"), width: 72))
}
```

`pkg#version` is the `#` directive-plane selector. The selector is dotted
numeric text such as `1.4` or `1.4.2`, not an operator range, and applies only
to a single-segment package name. `core.files#1.0` is not a package dependency.

`jet run stats.jet` collects inline references from the entry file and resolves
them into the module search from a matching copy under
`.jet/inline-deps/<name>/<version>/` or the documented fixture override, and
last from the toolchain's first-party battery of that name
(`Jetpack/Provider/Batteries/<name>`), when its package.jet declares a
version the selector matches, as a version dependency in package.jet resolves.
A loose file therefore uses a battery with `use web#0.1.0`. On
its first run, a reference to a package no local copy knows is fetched through
the configured package registry on the same path as `jet fetch --lock`: the
artifact is verified, ingested into the Hangar, copied to
`.jet/inline-deps/<name>/<version>/` and locked in `stats.jet.lock`, with no
`jet add` step. Later runs resolve from that copy offline. A local package
stays authoritative: when it has no matching version, the registry is not
asked. Resolution never executes dependency code. A reference that still
doesn't resolve, or one `jet check` or `jet build` meets without a local copy,
is E1253.

An exact `major.minor.patch` selector is pinned. A looser selector such as
`1.4` is accepted but emits L0203 until
`jet fetch --lock stats.jet` writes `stats.jet.lock`. The sidecar records the
script content hash, resolved versions, and content hashes; editing the script
makes the lock stale. `jet init stats.jet` lifts inline references into the
manifest's `deps` block without discarding their declarations.

## Editions and compatibility

A package may pin an edition with `edition: "2026"` in `package.jet`. The one
supported edition is `2026`, and it carries no edition-gated behavior; a
missing field uses that edition, as does a single-file `jet run file.jet`,
which has no edition marker. Any other edition is E2001. The
durable compatibility contract for patch, minor, major,
epoch, edition, migration, deprecation, and generated-code licensing lives in
[the release policy](release-policy.md).

## Tools and packages

Tool behavior and package mechanics are reference pages beside this
specification; they describe how the tools and the package manager apply the
language contract above:

- [Formatting and tests](Reference/formatting-and-tests.md): `jet fmt` and `jet test`.
- [Builds and language tools](Reference/build-and-language-tools.md): build options,
  deep checks, size-oriented builds, fault reports, output places, the language
  server, and the boundary parser contracts.
- [Interactive and semantic tools](Reference/interactive-tools.md): the REPL,
  `jet inspect expand`, the semantic index and codemods, semantic source import,
  the web development dashboard, the Canvas visual editor, the public front-end
  toolkit, and the command registry.
- [Packages and programmable builds](Reference/packages-and-builds.md): toolchain
  pins, package identity, manifest import boundaries and layers, permission
  purposes, sandboxed WASM packages, and programmable builds.

## Deliberately absent

These are intentional boundaries, not implied promises:

- Jet does not provide a general `Any` top type or a dynamically typed `any`
  value: no type exists that every value fits. Asking such a value for its type
  is answered only when the program runs, and anything could be stored in it.
  Values of different types share a list through a union
  (`[Int | String | Duration]`) or a trait the stored types opt into
  (`impl Duration.Field {}`). A type arm takes one type back and is checked
  when compiling: `if f == { .Duration(d) -> … else -> print(f) }` may name
  only a member of the union or a type that implements the trait.
  `reflect.of(x)` reads a value's type name and fields. A precise type, a
  generic, or a closed data carrier covers the rest.
- Stored-borrow reference fields and their `refs` expansion lens are absent.
  Borrowed views may still be used where their checked callable contract allows.
- Nested `#CLI` structs and implicit grouped flag prefixes are not part of the
  typed CLI shape.
- The registry is not an inline-script source resolver. Manifest-less inline
  dependencies resolve from the local managed cache or fixture and fail with
  E1253 when absent.
- A sandbox guest has no ambient host authority, dynamic export lookup, or
  missing-export fallback. New host imports require an explicit contract.
- Canvas owns no graph asset and no second parser or checker; its projection is
  not execution proof.
- Build actions have no unsandboxed fallback. Remote failure can use only the
  explicit sandboxed local binding.
- Runtime effect handlers, monads, and effect values are not part of the
  language; effects are checked and erased.
- Importers never infer unsupported foreign behavior, and the command does not
  silently discard omissions. Foreign-language support outside the published
  tier boundary requires the binder or an explicit importer contract.
- Spellings and routes outside the registry are not compatibility aliases. The command
  registry and its canonical grouped routes are the only CLI contract.
- The compiler is written in Jet and builds programs through its own back end;
  no Rust-hosted compiler or Rust emission path is part of the toolchain.

For teaching diagnostics, staged parser errors should point toward the current
operator spelling—for example, `and` should teach `&&`—rather than accepting a
foreign form.
