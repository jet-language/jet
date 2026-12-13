# Foreign language and data-schema binders

This reference documents the per-language foreign binders and data-schema
binders built on Jet's foreign-boundary model in
[the language specification](../spec.md#foreign-function-interfaces).

## Python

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
[`Examples/Interop/Languages/Python`](../../../Examples/Interop/Languages/Python); the generated
surface and effect spelling are asserted in [`Tests/Cases/FFIPython`](../../../Tests/Cases/FFIPython/).

## JavaScript and TypeScript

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

## Go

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

**Evidence.** Use [`Examples/Interop/Polyglot/PolyglotGo`](../../../Examples/Interop/Polyglot/PolyglotGo)
for the archive, handle, and close path.

## Fortran ISO C binding

**Binds.** `jet inspect bind fortran <source.f90> [--pkg <lib>] [-o <out.jet>]`
selects explicit `bind(C, name="...")` functions. Scalar
`integer(c_int64_t)` and `real(c_double)` inputs require `value`. Fixed-shape
input arrays use `intent(in)` and map to flat `[Int]` or `[Float]` values.

**Boundary.** The generated wrapper records every array extent and rejects a
list whose length differs from the declared shape before passing its pointer
through the private C ABI. The order is Fortran column-major order. Unsupported
shapes and gfortran failures use E3208, and calls carry `FFI`.

**Evidence.** The checked matrix fixture is
[`Examples/Interop/Polyglot/PolyglotFortran`](../../../Examples/Interop/Polyglot/PolyglotFortran).

## COBOL and copybooks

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
[`Examples/Interop/Languages/Cobol`](../../../Examples/Interop/Languages/Cobol).

## Java and the JVM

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
[`Examples/Interop/Polyglot/PolyglotJava`](../../../Examples/Interop/Polyglot/PolyglotJava).

## .NET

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
[`Examples/Interop/Polyglot/PolyglotDotNet`](../../../Examples/Interop/Polyglot/PolyglotDotNet).

## Tcl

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
[`Examples/Interop/Polyglot/PolyglotTcl`](../../../Examples/Interop/Polyglot/PolyglotTcl).

## Lua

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
[`Examples/Interop/Languages/Lua`](../../../Examples/Interop/Languages/Lua).

## Ada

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
fixture is [`Examples/Interop/Polyglot/PolyglotAda`](../../../Examples/Interop/Polyglot/PolyglotAda).

## Object Pascal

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

**Evidence.** See [`Examples/Interop/Polyglot/PolyglotPascal`](../../../Examples/Interop/Polyglot/PolyglotPascal).

## Dart and Flutter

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
[`Examples/Interop/Polyglot/PolyglotDart`](../../../Examples/Interop/Polyglot/PolyglotDart).

## PowerShell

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
[`Examples/Interop/Languages/PowerShell`](../../../Examples/Interop/Languages/PowerShell).

## Perl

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
[`Examples/Interop/Languages/Perl`](../../../Examples/Interop/Languages/Perl).

## Ruby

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
[`Examples/Interop/Languages/Ruby`](../../../Examples/Interop/Languages/Ruby).

## PHP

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
[`Examples/Interop/Languages/PHP`](../../../Examples/Interop/Languages/PHP).

## R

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
[`Examples/Interop/Languages/R`](../../../Examples/Interop/Languages/R).

## Octave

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
[`Examples/Interop/Languages/Octave`](../../../Examples/Interop/Languages/Octave).

## Windows COM automation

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
[`Examples/Interop/Polyglot/PolyglotCOM`](../../../Examples/Interop/Polyglot/PolyglotCOM).

## Data-schema binders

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
[`Bindings.jet`](../../../Compiler/JetCLI/Source/CLI/Bindings.jet) and
[`InspectB.jet`](../../../Compiler/JetCLI/Source/CLI/InspectB.jet).

