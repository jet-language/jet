# Copy-vs-Move IR, x86-64 Assembly, and Web Wasm Equivalence Receipt

- **Date:** 2026-12-12
- **Worktree / Commit:** `dev@13794c6afef`
- **Compiler binary:** `jet a0.0.47-dev` (x86-64 Linux host, pre-link x86-64 assembly via `jet emit` at `-O0`, `-O1`, `-O2` and WebAssembly via `jet build --os web`)
- **Canonical Sema authority:** `Compiler/JetSema/Source/Sema/Ownership/Copy.jet` (`sema_copy_is_copy`, `sema_copy_copyable_scalar`, `sema_copy_nominal_combine`, `sema_copy_enum_is_word`, `sema_copy_lends_view`) and `Compiler/JetSema/Source/Sema/Ownership/Checks.jet` (`sema_ownership_type_is_copy`, `sema_ownership_state_type_is_copy`)
- **Golden reference:** `Examples/Memory/RetainedCopy.jet` (verified exact match against `Examples/Memory/RetainedCopy.out` on `-O0`, `-O1`, `-O2`, and `jet build --os web` + `node`)

## 1. Canonical Semantic Predicate & Size-Bound Removal

One canonical Sema predicate (`sema_copy_is_copy` in `Compiler/JetSema/Source/Sema/Ownership/Copy.jet:1219`) decides whether an owning position may keep a value without a written `.copy()`:

1. **Plain data (`SemaCopyTypeFacts.copyable`):**
   - **Scalars (`sema_copy_copyable_scalar`, lines 436–446):** `Bool`, `Char`, `U8`/`I8`/`U16`/`I16`/`U32`/`I32`/`U64`/`I64` (`IntN`), `F32`, `Float` (`F64`), `Unit`, `Never`, `IOOperation`, `Measure`, `Ptr<T>`, `Quantity`/`InlineRange` over a copyable base, and `Tagged` values excluding internal lock/allocator markers (`AllocatorView`, `SharedGuardRead`, `SharedGuardEdit`).
   - **Arbitrary-precision `Int` (`D-NO-HIDDEN-COPY1=A` / `D-VERDICT-7061-2`):** included in `sema_copy_copyable_scalar` (line 438). Inline 63-bit integers copy their single tagged word; heap-backed big integers share immutable limbs by reference count (`jet_rt_int_clone`) without heap allocation or limb deep copy. Measured separately in §3 so the tag test and cold refcount call are documented explicitly alongside pure bitwise types.
   - **Recursive plain nominals & tuples (`sema_copy_nominal_combine`, lines 966–1009; `.Tuple`, lines 709–726):** any `struct`, `distinct`, payload-free field-free `enum` (`sema_copy_enum_is_word`), or tuple whose every part is recursively `copyable`, with `!resource`, `!linear`, `!never_copy`, `!heap`, `!observable_clock`, `!holds_resource`, and `complete`.
   - **No size cap:** the legacy 32-byte struct cap is deleted. A plain struct of 16 bytes (`Point`), 24 bytes (`Plain`), 64 bytes (`Wide`), or 256 bytes (`Huge`) lowers both copy and move to the exact same byte transfer (`copy_bytes` in IR; QWORD moves or `rep movs` on x86-64; `memory.copy` in WebAssembly).
2. **Borrowing view (`sema_copy_lends_view`, lines 514–519):** non-string `View<T>` (24-byte uncounted slice header) copies identically to its move with zero allocation, zero refcount, and zero drop; lifetime safety is enforced separately by the view escape checks.
3. **Everything else requires a written `.copy()` or cannot copy:** `String`, `[T]`, `[K: V]`, `fn(...)`, `Shared<T>`, `Option<T>`, `Result<T, E>`, `FixedList`, `Union`, any struct/tuple holding them (e.g. `Holder`), and any `Close` resource, `#!Copy`, or `#Linear` type.

## 2. Measurement Methodology

To prevent single-call leaf inlining or dead-code elimination from hiding per-function transfer code, every shape `T` is compiled as a paired harness with `--inline off --dead-code keep`:

- **Copy side (`dup_<T>`):** `fn(x: T) -> T { y: x; y }` — reads borrowed parameter `x`, binds owned local `y` via an unwritten copy (or `y: x.copy()` for non-plain shapes), and returns `y`.
- **Move side (`fwd_<T>` / `move_<T>`):** `fn(x: ^^T) -> T { y: x; y }` for plain types and `fn(x: ^^T) -> T { y: x.move(); y }` (or direct return `x`) for owning types — transfers ownership without duplication.
- **Commands:**
  - Slot IR: `jet emit --ir <harness.jet>`
  - Native x86-64 assembly: `jet emit -O0 --inline off --dead-code keep --asm <harness.jet>` (repeated for `-O1` and `-O2`)
  - WebAssembly bytecode: `jet build --os web --inline off --dead-code keep --output-dir <dir> <harness.jet>`, comparing exact function code bodies from `app.wasm` matched by the Wasm `name` section
  - Negative Sema checks: `jet check --json <neg_harness.jet>`

For every pair, we compare **exact emitted machine-code byte sequences** (`hex` opcodes per instruction on x86-64 O0/O1/O2; raw code-section byte buffers in `app.wasm`) and enumerate every `call` target.

## 3. Measured Results: Accepted Move-Equivalent Plain-Data Shapes

All 22 plain-data shapes below (from 0B `Unit` and 1B `Bool` up to 256B `Huge` and nested `Pose`) emit **100% byte-for-byte identical machine code** between `dup_<T>` (unwritten copy) and `fwd_<T>` (move) across **x86-64 O0, x86-64 O1, x86-64 O2, and Web Wasm**, with **0 runtime calls, 0 heap allocations, 0 reference counts, and 0 drops**.

| Shape | Layout / Size | x86-64 `-O0` (dup / fwd) | x86-64 `-O1` (dup / fwd) | x86-64 `-O2` (dup / fwd) | Web Wasm `app.wasm` (dup / fwd) | Runtime / Heap / RC Calls |
|---|---|---|---|---|---|---|
| `Unit` | 0 B (empty) | 31 B / 31 B (**IDENTICAL**) | 8 B / 8 B (**IDENTICAL**) | 8 B / 8 B (**IDENTICAL**) | 22 B / 22 B (**IDENTICAL**) | none (`[]`) |
| `Bool` | 1 B scalar | 70 B / 70 B (**IDENTICAL**) | 18 B / 18 B (**IDENTICAL**) | 18 B / 18 B (**IDENTICAL**) | 26 B / 26 B (**IDENTICAL**) | none (`[]`) |
| `Char` | 4 B scalar | 66 B / 66 B (**IDENTICAL**) | 14 B / 14 B (**IDENTICAL**) | 14 B / 14 B (**IDENTICAL**) | 26 B / 26 B (**IDENTICAL**) | none (`[]`) |
| `U8` | 1 B word | 74 B / 74 B (**IDENTICAL**) | 22 B / 22 B (**IDENTICAL**) | 22 B / 22 B (**IDENTICAL**) | 26 B / 26 B (**IDENTICAL**) | none (`[]`) |
| `I8` | 1 B word | 74 B / 74 B (**IDENTICAL**) | 22 B / 22 B (**IDENTICAL**) | 22 B / 22 B (**IDENTICAL**) | 26 B / 26 B (**IDENTICAL**) | none (`[]`) |
| `U16` | 2 B word | 74 B / 74 B (**IDENTICAL**) | 22 B / 22 B (**IDENTICAL**) | 22 B / 22 B (**IDENTICAL**) | 26 B / 26 B (**IDENTICAL**) | none (`[]`) |
| `I16` | 2 B word | 74 B / 74 B (**IDENTICAL**) | 22 B / 22 B (**IDENTICAL**) | 22 B / 22 B (**IDENTICAL**) | 26 B / 26 B (**IDENTICAL**) | none (`[]`) |
| `U32` | 4 B word | 74 B / 74 B (**IDENTICAL**) | 22 B / 22 B (**IDENTICAL**) | 22 B / 22 B (**IDENTICAL**) | 26 B / 26 B (**IDENTICAL**) | none (`[]`) |
| `I32` | 4 B word | 74 B / 74 B (**IDENTICAL**) | 22 B / 22 B (**IDENTICAL**) | 22 B / 22 B (**IDENTICAL**) | 26 B / 26 B (**IDENTICAL**) | none (`[]`) |
| `U64` | 8 B word | 66 B / 66 B (**IDENTICAL**) | 14 B / 14 B (**IDENTICAL**) | 14 B / 14 B (**IDENTICAL**) | 26 B / 26 B (**IDENTICAL**) | none (`[]`) |
| `I64` | 8 B word | 66 B / 66 B (**IDENTICAL**) | 14 B / 14 B (**IDENTICAL**) | 14 B / 14 B (**IDENTICAL**) | 26 B / 26 B (**IDENTICAL**) | none (`[]`) |
| `F32` | 4 B float | 80 B / 80 B (**IDENTICAL**) | 24 B / 24 B (**IDENTICAL**) | 24 B / 24 B (**IDENTICAL**) | 31 B / 31 B (**IDENTICAL**) | none (`[]`) |
| `Float` (`F64`) | 8 B float | 72 B / 72 B (**IDENTICAL**) | 24 B / 24 B (**IDENTICAL**) | 24 B / 24 B (**IDENTICAL**) | 35 B / 35 B (**IDENTICAL**) | none (`[]`) |
| `Ptr<I64>` | 8 B pointer | 66 B / 66 B (**IDENTICAL**) | 14 B / 14 B (**IDENTICAL**) | 14 B / 14 B (**IDENTICAL**) | 26 B / 26 B (**IDENTICAL**) | none (`[]`) |
| `Color` (payload-free enum) | 8 B word | 66 B / 66 B (**IDENTICAL**) | 14 B / 14 B (**IDENTICAL**) | 14 B / 14 B (**IDENTICAL**) | 26 B / 26 B (**IDENTICAL**) | none (`[]`) |
| `Meter` (`distinct Float`) | 8 B float | 72 B / 72 B (**IDENTICAL**) | 24 B / 24 B (**IDENTICAL**) | 24 B / 24 B (**IDENTICAL**) | 35 B / 35 B (**IDENTICAL**) | none (`[]`) |
| `{x: Float, y: Float, on: Bool}` | 24 B tuple | 164 B / 164 B (**IDENTICAL**) | 109 B / 109 B (**IDENTICAL**) | 109 B / 109 B (**IDENTICAL**) | 92 B / 92 B (**IDENTICAL**) | none (`[]`) |
| `Point` (2× `Float`) | 16 B struct | 140 B / 140 B (**IDENTICAL**) | 85 B / 85 B (**IDENTICAL**) | 85 B / 85 B (**IDENTICAL**) | 92 B / 92 B (**IDENTICAL**) | none (`[]`) |
| `Plain` (`Float, Float, Bool`) | 24 B struct | 164 B / 164 B (**IDENTICAL**) | 109 B / 109 B (**IDENTICAL**) | 109 B / 109 B (**IDENTICAL**) | 92 B / 92 B (**IDENTICAL**) | none (`[]`) |
| `Wide` (8× `Float`, >32 B) | 64 B struct | 287 B / 287 B (**IDENTICAL**) | 238 B / 238 B (**IDENTICAL**) | 238 B / 238 B (**IDENTICAL**) | 99 B / 99 B (**IDENTICAL**) | none (`[]`) |
| `Huge` (32× `Float`, >32 B) | 256 B struct | 143 B / 143 B (**IDENTICAL**) | 94 B / 94 B (**IDENTICAL**) | 94 B / 94 B (**IDENTICAL**) | 99 B / 99 B (**IDENTICAL**) | none (`[]`) |
| `Pose` (`Point` + `Color` + tuple) | 32 B nested | 188 B / 188 B (**IDENTICAL**) | 133 B / 133 B (**IDENTICAL**) | 133 B / 133 B (**IDENTICAL**) | 95 B / 95 B (**IDENTICAL**) | none (`[]`) |

**Borrowing `View<I64>` (`sema_copy_lends_view`):**
- `dup_view(x: View<I64>) -> Int { v1: x; v2: x; v1.len() + v2.len() }`: O0 = 225 B, O1 = 79 B, O2 = 79 B; only call is `<jet_int_add>` for `v1.len() + v2.len()`.
- `fwd_view(x: ^^View<I64>, y: ^^View<I64>) -> Int { v1: x; v2: y; v1.len() + v2.len() }`: O0 = 232 B, O1 = 79 B, O2 = 79 B; only call is `<jet_int_add>`.
- Zero heap allocation, zero reference counting, and zero drop on both native and Web.

**Two-transfer aggregate check (`pair_wide_copy` vs `pair_wide_move`):**
- `pair_wide_copy(x: ^^Wide) -> {a: Wide, b: Wide} { {a: x, b: x} }`: O0 = 246 B, O1 = 183 B, O2 = 183 B, calls = `[]` (unwritten copy + last-use move of 64B struct in one body).
- `pair_wide_move(x: ^^Wide, y: ^^Wide) -> {a: Wide, b: Wide} { {a: x, b: y} }`: O0 = 250 B, O1 = 186 B, O2 = 186 B, calls = `[]` (3B delta solely from loading the second parameter register `rsi`).

## 4. Measured Results: Counted `Int` Exception (`D-NO-HIDDEN-COPY1=A` / `D-VERDICT-7061-2`)

Under `D-NO-HIDDEN-COPY1=A` as amended by `D-VERDICT-7061-2`, arbitrary-precision `Int` stays implicitly reusable without `.copy()`, because an inline 63-bit integer copies its single word and a heap-backed big integer shares immutable limbs by refcount (`jet_rt_int_clone`) without heap allocation or limb deep copy. Because of the inline-tag check and cold refcount branch, `Int` is **not** byte-identical to a pure move:

| Function | Layout | x86-64 `-O0` | x86-64 `-O1` | x86-64 `-O2` | Web Wasm | Calls at `-O2` |
|---|---|---|---|---|---|---|
| `move_int_ret(x: ^^Int) -> Int { x }` | 8 B tagged | 62 B | 14 B | 14 B | 26 B | `[]` |
| `copy_int_bind(x: Int) -> Int { y: x; y }` | 8 B tagged | 104 B | 50 B | 50 B | 36 B | `[<jet_rt_int_clone>]` (cold path only) |
| `copy_point_int(x: PointInt) -> PointInt { y: x; y }` | 16 B (`x: Int, y: Int`) | 235 B | 147 B | 147 B | 125 B | `[<jet_rt_int_clone>, <jet_rt_int_clone>]` (cold paths only) |

On x86-64 `-O2`, `copy_int_bind` checks the inline tag in 3 instructions (`mov rdx, rbx; add rdx, rdx; jo +32`) and falls straight through to `mov rax, rbx; ret` for every 63-bit inline integer (zero calls, zero allocations); on heap big-ints (`jo` taken), `<jet_rt_int_clone>` increments the shared limb refcount without allocating. On Web Wasm (`Compiler/JetWeb/Source/Web/Select.jet:701`, `web_int_route`), `IROp.Copy` emits the identical inline-bit test (`web_inline_test`) with a cold `call jet_rt_int_clone`.

## 5. Measured Results: Non-Plain Owning, Handle, and Restricted Shapes

Every non-plain owning or handle shape is **refused** on unwritten retained reuse and emits non-trivial clone/retain/allocation work on explicit `.copy()` that `.move()` avoids:

| Shape | Unwritten Local Reuse Verdict | Read-Param Ownership Verdict | `.move()` `-O2` / Wasm | `.copy()` `-O2` / Wasm | Extra Work in `.copy()` (`-O2` Calls) |
|---|---|---|---|---|---|
| `String` | `E0209` (`Jet.MoveWithoutMarker`) + Safe `.copy()` fix | `E0120` + Safe `.copy()` fix | 85 B / 73 B (`[]`) | 120 B / 71 B | SSO tag check + `<jet_rt_string_clone_into>` (heap alloc for non-SSO) |
| `[Int]` (`List<Int>`) | `E0209` (`Jet.MoveWithoutMarker`) + Safe `.copy()` fix | `E0120` + Safe `.copy()` fix | 85 B / 73 B (`[]`) | 204 B / 139 B | buffer refcount / uniqueness + `<unique>`, `<jet_rt_panic_overflow>` |
| `[String: Int]` (`Map`) | `E0209` (`Jet.MoveWithoutMarker`) + Safe `.copy()` fix | `E0120` + Safe `.copy()` fix | 85 B / 73 B (`[]`) | 127 B / 116 B | header retain + `<jet_rt_panic_overflow>` |
| `fn(I64) -> I64` | `E0209` (`Jet.MoveWithoutMarker`) + Safe `.copy()` fix | `E0120` + Safe `.copy()` fix | 187 B / 237 B | 229 B / 329 B | extra `<jet_rt_native_closure_retain>` (+42 B native, +92 B Wasm) |
| `Shared<I64>` | `E0209` (`Jet.MoveWithoutMarker`) + Safe `.copy()` fix | `E0120` + Safe `.copy()` fix | 14 B / 26 B (`[]`) | 52 B / 58 B | `<jet_rt_native_shared_clone>`, `<jet_ir_stop_poll>` |
| `Holder` (`Int` + `String`) | `E0209` (`Jet.MoveWithoutMarker`) + Safe `.copy()` fix | `E0120` + Safe `.copy()` fix | 101 B / 73 B (`[]`) | 171 B / 116 B | `<jet_rt_int_clone>` + `<jet_rt_string_clone_into>` |
| `I64?` (`Option`) | `E0209` (`Jet.MoveWithoutMarker`) + Safe `.copy()` fix | `E0120` + Safe `.copy()` fix | — | — | boxed optional carrier; excluded from `copyable` |
| `I64 Fail!` (`Result`) | `E0209` (`Jet.MoveWithoutMarker`) + Safe `.copy()` fix | `E0120` + Safe `.copy()` fix | — | — | boxed result carrier; excluded from `copyable` |
| `Res` (`impl Close`) | `E0121` (`Jet.UseAfterMove`, no `.copy()` fix) | `E0120` | — | `E0211` (`Jet.CopyNotSupported`) | duplicating cleanup duty is forbidden |
| `#!Copy` struct | `E0121` (`Jet.UseAfterMove`, no `.copy()` fix) | `E0120` | — | `E0211` (`Jet.CopyNotSupported`) | explicit `#!Copy` restriction |
| `#Linear` struct | `E0121` (`Jet.UseAfterMove`, no `.copy()` fix) | `E0120` | — | `E0211` (`Jet.CopyNotSupported`) | linear consumption duty forbids copy |

## 6. Verbatim IR & x86-64 `-O2` Disassembly Excerpts

### 6.1 Plain Scalar (`Bool`, 1 B): Byte-Identical 18 B

```asm
fn dup_bool (18 bytes):                         fn fwd_bool (18 bytes):
  +0x0000  55              push   rbp             +0x0000  55              push   rbp
  +0x0001  48 89 e5        mov    rbp,rsp         +0x0001  48 89 e5        mov    rbp,rsp
  +0x0004  48 0f b6 ff     movzx  rdi,dil         +0x0004  48 0f b6 ff     movzx  rdi,dil
  +0x0008  49 89 f8        mov    r8,rdi          +0x0008  49 89 f8        mov    r8,rdi
  +0x000b  4c 89 c0        mov    rax,r8          +0x000b  4c 89 c0        mov    rax,r8
  +0x000e  31 d2           xor    edx,edx         +0x000e  31 d2           xor    edx,edx
  +0x0010  5d              pop    rbp             +0x0010  5d              pop    rbp
  +0x0011  c3              ret                    +0x0011  c3              ret
```

### 6.2 Plain Float (`Float`, 8 B): Byte-Identical 24 B

```asm
fn dup_f64 (24 bytes):                          fn fwd_f64 (24 bytes):
  +0x0000  55              push   rbp             +0x0000  55              push   rbp
  +0x0001  48 89 e5        mov    rbp,rsp         +0x0001  48 89 e5        mov    rbp,rsp
  +0x0004  48 83 ec 10     sub    rsp,0x10        +0x0004  48 83 ec 10     sub    rsp,0x10
  +0x0008  44 0f 28 c0     movaps xmm8,xmm0       +0x0008  44 0f 28 c0     movaps xmm8,xmm0
  +0x000c  41 0f 28 c0     movaps xmm0,xmm8       +0x000c  41 0f 28 c0     movaps xmm0,xmm8
  +0x0010  31 d2           xor    edx,edx         +0x0010  31 d2           xor    edx,edx
  +0x0012  48 8d 65 00     lea    rsp,[rbp+0x0]   +0x0012  48 8d 65 00     lea    rsp,[rbp+0x0]
  +0x0016  5d              pop    rbp             +0x0016  5d              pop    rbp
  +0x0017  c3              ret                    +0x0017  c3              ret
```

### 6.3 Plain Aggregates Beyond Legacy 32 B Cap (`Wide` 64 B & `Huge` 256 B)

Slot IR is instruction-for-instruction identical for `dup_wide` vs `fwd_wide` (64 B) and `dup_huge` vs `fwd_huge` (256 B):

```text
fn dup_huge / fwd_huge  params=1 result=Huge
  s0 param x: Aggregate/256
  s1 local y: Aggregate/256
  s2 temp _: Aggregate/256
  0: stack_address s1 <- 256 8 -1
  1: copy_bytes 1 0 256
  2: stack_address s2 <- 256 8 -1
  3: copy_bytes 2 1 256
  4: const s3 <- 0 -1 -1
  5: const s4 <- 1 -1 -1
  6: return 2 -1 -1
```

x86-64 `-O2` for `dup_huge` and `fwd_huge` (both 94 bytes, identical opcodes; zero calls):

```asm
  +0x0000  55                    push   rbp
  +0x0001  48 89 e5              mov    rbp,rsp
  +0x0004  48 81 ec 10 02 00 00  sub    rsp,0x210
  +0x000b  48 89 7d f8           mov    QWORD PTR [rbp-0x8],rdi
  +0x000f  49 89 f0              mov    r8,rsi
  +0x0012  48 8d 85 f8 fe ff ff  lea    rax,[rbp-0x108]
  +0x0019  49 89 c1              mov    r9,rax
  +0x001c  49 8d 30              lea    rsi,[r8]
  +0x001f  49 8d 39              lea    rdi,[r9]
  +0x0022  b9 00 01 00 00        mov    ecx,0x100
  +0x0027  f3 a4                 rep movs BYTE PTR [rdi],BYTE PTR [rsi]
  +0x0029  49 8d 31              lea    rsi,[r9]
  +0x002c  48 8d bd f8 fd ff ff  lea    rdi,[rbp-0x208]
  +0x0033  b9 00 01 00 00        mov    ecx,0x100
  +0x0038  f3 a4                 rep movs BYTE PTR [rdi],BYTE PTR [rsi]
  +0x003a  48 8d 95 f8 fd ff ff  lea    rdx,[rbp-0x208]
  +0x0041  48 8b 45 f8           mov    rax,QWORD PTR [rbp-0x8]
  +0x0045  48 8d 32              lea    rsi,[rdx]
  +0x0048  48 8d 38              lea    rdi,[rax]
  +0x004b  b9 00 01 00 00        mov    ecx,0x100
  +0x0050  f3 a4                 rep movs BYTE PTR [rdi],BYTE PTR [rsi]
  +0x0052  48 8b 45 f8           mov    rax,QWORD PTR [rbp-0x8]
  +0x0056  31 d2                 xor    edx,edx
  +0x0058  48 8d 65 00           lea    rsp,[rbp+0x0]
  +0x005c  5d                    pop    rbp
  +0x005d  c3                    ret
```

### 6.4 Contrast: `Int` (Inline Fast Path + Cold Refcount) vs `String` (Explicit `.copy()` Heap Clone)

```asm
; copy_int_bind (50 bytes): inline fast path, cold refcount only on BigInt
  +0x0009  48 89 fb              mov    rbx,rdi
  +0x000c  48 89 da              mov    rdx,rbx
  +0x000f  48 01 d2              add    rdx,rdx
  +0x0012  70 0c                 jo     0x20 <+32>     ; cold: heap BigInt only
  +0x0014  48 89 d8              mov    rax,rbx        ; inline 63-bit Int: zero calls
  ...
  +0x0028  e8 00 00 00 00        call   <jet_rt_int_clone>

; move_string (85 bytes, 0 calls) vs copy_string (120 bytes):
; copy_string tests SSO tag and calls <jet_rt_string_clone_into> on heap strings
  +0x0010  48 8b 43 10           mov    rax,QWORD PTR [rbx+0x10]
  +0x0014  48 c1 e0 08           shl    rax,0x8
  +0x0018  74 0e                 je     0x28 <+40>
  +0x001a  48 8b 43 10           mov    rax,QWORD PTR [rbx+0x10]
  +0x001e  48 c1 f8 38           sar    rax,0x38
  +0x0022  48 83 f8 c0           cmp    rax,0xffffffffffffffc0
  +0x0026  7c 42                 jl     0x6a <+106>    ; heap String -> clone
  ...
  +0x0071  e8 00 00 00 00        call   <jet_rt_string_clone_into>
```

## 7. Golden Verification

`Examples/Memory/RetainedCopy.jet` (covering unwritten reuse of `Bool`, `Float`, 24 B `Plain`, 64 B `Wide`, and `Int`, beside explicit `.copy()` for `String`, `Holder`, and `held.name`, read-param borrow, last-use move into `^^[Int]`, and `#run` compile-time parity):

- `jet run -O0 Examples/Memory/RetainedCopy.jet` vs `Examples/Memory/RetainedCopy.out`: **exact match**
- `jet run -O1 Examples/Memory/RetainedCopy.jet` vs `Examples/Memory/RetainedCopy.out`: **exact match**
- `jet run -O2 Examples/Memory/RetainedCopy.jet` vs `Examples/Memory/RetainedCopy.out`: **exact match**
- `jet build --os web Examples/Memory/RetainedCopy.jet` + `node app.js` vs `Examples/Memory/RetainedCopy.out`: **exact match**
