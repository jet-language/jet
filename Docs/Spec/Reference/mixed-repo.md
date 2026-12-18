# Mixed-repository adoption

A mixed repository keeps Jet sources and a native C-ABI host or library in one
package while the Jet program calls a checked `#Import c.<lib>: module` boundary
(or an external bridge package built over the C ABI). This guide is for
maintainers wiring that repository and for reviewers reading the native boundary.
Native `Library` output is checked by
[`Tests/Cases/LibraryOutputs/`](../../../Tests/Cases/LibraryOutputs/).

## Repository shape

Keep the native source, Jet entry, and `package.jet` manifest in one package:

```text
package.jet
run.jet
native/counter.h / native/counter.c   # C or C-ABI archive
```

Compile the native archive with an ordinary Jet build program (`Exec`, `FS`,
`Env`) or your existing host build tool, and declare its directory in
`package.jet` `deps:`. External bridge packages under
[`Jetpack/Bridges/`](../../../Jetpack/Bridges/) expand higher-level C headers,
Python, or Rust declarations into `#Import c.<lib>: module` bindings at compile
time via `DSL` + `ExpandItems`.

## Daily loop

Run these commands from the package root:

```sh
jet check run.jet
jet build --profile debug run.jet
jet test --coverage --profile debug run.jet
jet run --profile debug run.jet
jet perf run run.jet --profile debug --out .jet/profile.jettrace
jet perf view .jet/profile.jettrace --json
jet debug run.jet
```

`jet test --coverage` reports function and branch coverage for the checked Jet
surface. `jet perf` writes the versioned `jet.trace` v2 envelope and retains Jet
source identity. `jet debug` uses the Jet source debugger for pure Jet code. A
program with a foreign call is routed to the native debugger backend; the
source map stops at the Jet/native boundary. The tools retain the Jet location
and mark foreign frames or address ranges unavailable when they cannot prove a
mapping. They do not guess a foreign location from a name or stripped bytes.

The release-profile run is available when the host fixture needs the optimized
boundary:

```sh
jet run --profile release run.jet
```

## C ABI dependencies and imports

Declare local native archives and system libraries in `package.jet`:

```text
deps: { counter: c@"./native", pthread: c@system }
```

Bind each C symbol with a checked Jet signature in `#Import c.<lib>: module`:

```jet ignore
use counter: c.counter

#Import c.counter: module {
    add_i32: fn(a: I32, b: I32) -> I32 = "counter_add_i32"
}
```

Every call into `counter` records `FFI("counter")`, which must be covered by an
explicit `FFI("counter")` or `FFI` grant in `authority.allow` (or
`authority.grants` for dependencies). A missing link target reports `E3201` at
build time rather than guessing undeclared link flags.

## Boundary limits

Mixed repositories compile native C/C++/Rust archives with the selected host
toolchain or an ordinary Jet build program, then invoke Jet check, test, run,
debug, and perf surfaces. Use the dedicated
[foreign build host](foreign-build-hosts.md) contract when CMake, Make, Gradle,
Bazel, or MSBuild owns the top-level build.

The native Library host boundary is explicit: C hosts link the generated
`#Export(c)` ABI and `.jetlib` metadata, while calling out from Jet always
crosses `#Import c.<lib>: module` directly or through an external bridge
package. Debugger stepping, profiler samples, and coverage retain Jet source
identity across that boundary and disclose unavailable foreign native detail
when the tool cannot prove it. This is an attribution boundary, not a
name-based fallback.
