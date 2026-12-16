# Interop

Calling C libraries, inline C, and C ABI projections.

Run a lesson from the repository root, for example `jet run Examples/Interop/<Lesson>.jet`. Each lesson's expected output sits beside it as `<Lesson>.out`.

## Lessons

- [Murmur3](Murmur3/) — MurmurHash3_x86_32 port.

## FFI

- [FFI](FFI/FFI.jet) — Calling libc through `#Import c.c: module` with a scoped `FFI("c")` grant.
- [InlineC](FFI/InlineC.jet) — Audited `#FFI(c)` inline C bodies.
- [LibraryGrant](FFI/LibraryGrant.jet) — A foreign-library grant names one library: `FFI("c")` lets this package call into the C library its key `c` names (libc) and into no other C library.
- [NativeC](FFI/NativeC/) — A C library binds through `#Import c.<lib>`: each symbol gets a Jet signature, so signed, unsigned, float, Bool, String and write-back `^` arguments cross the C ABI as checked Jet values.
- [PlainC](FFI/PlainC.c) — A C file runs with plain `jet run PlainC.c`: Jet tells its language by the extension, compiles and links it with the C toolchain Jet programs use, and runs it.
