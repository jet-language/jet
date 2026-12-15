# Interop

Calling C, foreign-language bridges, foreign projections, and programs in other languages.

Run a lesson from the repository root, for example `jet run Examples/Interop/<Lesson>.jet`. Each lesson's expected output sits beside it as `<Lesson>.out`.

## Lessons

- [Murmur3](Murmur3/) — MurmurHash3_x86_32 port.

## FFI

- [Callbacks](FFI/Callbacks/)
- [InlineC](FFI/InlineC.jet)
- [LibraryGrant](FFI/LibraryGrant.jet) — A foreign-library grant names one library: `FFI("c")` lets this package call into the C library its key `c` names (libc) and into no other C library.
- [NativeC](FFI/NativeC/) — A C library binds through `#Import c.<lib>`: each symbol gets a Jet signature, so signed, unsigned, float, Bool, String and write-back `^` arguments cross…
- [OpaqueHandles](FFI/OpaqueHandles/) — Generated opaque C handles stay checked at the Jet boundary.
- [PlainC](FFI/PlainC.c) — A C file runs with plain `jet run PlainC.c`: Jet tells its language by the extension, compiles and links it with the C toolchain Jet programs use, and runs it.

## Bridges

- [CHeader](FFI/Bridges/CHeader/) — A C header binds through an ordinary library, not the compiler.
- [Python](FFI/Bridges/Python/) — Python is an ordinary library over `deps:`.
- [Rust](FFI/Bridges/Rust/) — Rust is an ordinary library over `deps:`.

## Languages

- [GuestLibrary](Languages/GuestLibrary/) — Package used by the lessons beside it.
