# Design review: packed layout and misaligned packed-field access (#6520, focus c8)

Date: 2026-12-14. Reviewer role: principal memory-layout and backend architect.
Type: pre-build design review (AGENTS.md "Design review before build"). This review is
read-only. It changes no card, criterion or code. It records findings, a verdict and
proposed criteria and ballots for the owner and the card's closer.

## 1. Scope and identity

- Card #6520, "Build `#Layout(packed)` and first-argument align (D-JAI-LAYOUT1), and add
  proven `#Policy` promises". Tower epoch **G7**, phase planning, P2 (see gap G-6).
- Focus: criterion c8, quoted exactly from Tower:
  > Extend the packed packet case (c1/c6/c7) with a multi-byte field one byte past an
  > aligned base and a naturally aligned control. Read and replace the field by value on
  > O0, O1, O2 and web; compare exact target-order bytes and unchanged guard bytes on both
  > sides. For view, pin and atomic operations where supported, demonstrate that a possibly
  > misaligned location never acquires an unjustified alignment or atomic guarantee. Check a
  > safe implementation or registered refusal against the aligned case; do not add a new
  > operation.
- c8 depends on c1 (packed builds), c6 (layout facts, align, Atomic) and c7 (IPv4
  round-trip). This review covers enough of each to make c8 buildable. It does not cover
  c2 (`#Policy`).
- Source read at `dev` worktree HEAD `743ace5c7a0`.
- Probes were run with the installed compiler `jet a0.0.47 (b818104241, 2026-12-06,
  alpha)`, which is the same binary as the current seed. This compiler is **not** built
  from `743ace5c7a0`. Every code path a probe exercised was re-read at HEAD and is
  unchanged. The two load-bearing probes were also reproduced on a dev Batch-21 build
  (`jet@a0.0.47#c2e7ddaf…`): the placement mismatch (`#Layout(c)` `{U8, U16}`
  reflects size 4 against an IR stride of 8, and `{Char, U32}` reflects 8 against 16),
  and the scalar-pin internal error ("pin of a U32 place", exit 101). Probe files lived
  in scratch outside the repo and are not committed.

## 2. Authority stack (ratified, read on Tower this session)

| Decision | What it fixes for this card |
|---|---|
| D-JAI-LAYOUT1=A | Spelling **`#Layout(c, packed)`**. Packed fields use unaligned loads and stores. Every borrow position (reference, method receiver, view parameter, interpolation) takes a **copy**. An explicit write borrow of a packed field is a registered error, and so is a method that changes a packed field through a reference ("Assign the field instead"). **Atomic and Rel fields are not allowed** in a packed struct. With `align(N)` the struct's alignment is N and fields stay unpadded. `{tag: U8, length: U32}` has size 5. Layout types use sized fields, and Int is refused under `#Layout(c)` (D-REPRC1). The ballot text uses older spellings (`prep`, `$`, `&`), which respell mechanically: `&` becomes `^`, and Jet has no `&`. |
| D-PLACE1=A | `T.reflect().layout` size and alignment facts. Alignment is spelled only as `#Layout(c, align(N))`. `Atomic<T>` is a closed scalar set: ordinary operations are SeqCst, and `publish`/`observe` are release/acquire. |
| D-ATOMIC-WIDTH1=A | Adds I64, keeps the one-word cell layout, and keeps exact Int growable and nonblocking. |
| D-LAYOUT-SHOW1 | The card cites option B: every type's size is a language value (`T.reflect().layout.size`). |

**The ballots do not ratify a first-argument `#Layout(align(N))` or a bare
`#Layout(packed)`.** D-PLACE1 put alignment inside `#Layout(c, align(N))`, and
D-JAI-LAYOUT1 spells packed as the second argument of `c`. The card title and c1 use other
spellings, and nothing in the ratified text supports them. This review does not reword c1;
the mismatch is an owner question (ballot B-1).

## 3. Current state (HEAD `743ace5c7a0`)

### 3.1 Grammar and registry
- `Compiler/JetFoundation/Data/Syntax/PackageFiles.jet:292-317` registers `LAYOUT_PACKED:
  "packed"` with a `(reserved)` comment, next to `LAYOUT_C`, `LAYOUT_ALIGN` and
  `LAYOUT_COLUMNAR`.
- In `Compiler/JetParser/Source/Parser/DeclarationMarkers.jet`,
  `parser_layout_marker_fact` (158-258) and `parser_layout_grouped_fact` (294-354) accept
  only `c`, `c, align(N)`, `c, align(target, N)` and `columnar`. Two functions refuse
  packed forms with E1105 (`Jet.ReservedPackedLayout`, `Compiler/Prelude/Diagnostics.jet:15384`):
  `parser_layout_variant_refusal` (268-274) handles first-argument `packed` and `align`,
  and `parser_layout_struct_bare_argument` (280-290) handles `#Layout(c, packed)`. Parser
  tests: `Compiler/JetParser/Tests/LayoutMarker.jet:75-87`. UI snapshots:
  `Tests/UI/layout_c_packed_reserved.*`, `layout_unknown_variant.*`,
  `layout_unsupported_variant.*`. The lossless-format list is at
  `Compiler/JetCLI/Tests/FmtLossless.jet:2038`. The spec text is at
  `Docs/Spec/spec.md:1577-1592`.
- The AST is `Compiler/JetFoundation/Source/AST/Items.jet:1114-1118`: `StructLayout: enum
  { C, CAligned(alignment, target), Columnar }`.

### 3.2 Two placement engines that disagree (I8, and a #6203 regression)
- **Reflection and facts** (`Compiler/JetFoundation/Source/Target/Layout.jet`).
  `jet_target_layout_struct_facts_inner_named` (578-599) sends every `#Layout` struct to
  `jet_target_layout_aggregate` (956-986). That function uses C rules: Char is 4 bytes and
  the size is `align_up(cursor, max_align)`. `.CAligned` goes through
  `jet_target_layout_aligned_struct_facts` (1237-1245).
- **IR rows** (`Compiler/JetIR/Source/BuildTypes.jet`). `ir_struct_members_in`
  (2968-3000) places every struct with `jet_target_layout_place` and forces Aggregate
  members to alignment 8 (2992). `ir_struct_size` (3014-3021) calls
  `jet_target_layout_aggregate_size` (`Layout.jet:651-654`), which rounds to whole words
  with a minimum of 8 and always reports alignment 8. The IR rows ignore the `CAligned`
  alignment. Char is 8 bytes in the IR rows (292-344).
- `Layout.jet:625-633` claims that codegen and reflection share one placement. **A probe
  shows they do not.** Results at O0 and O2 with a0.0.47:

  | Type | Reflected | Compiled |
  |---|---|---|
  | `#Layout(c) {a: U8, b: U16}` | size 4, `b@2` | stride 8, `b@2` |
  | `#Layout(c) {c: Char, x: U32}` | size 8, `x@4` | stride 16, `x@8` |

  This breaks #6203 c7 (status *met*): "sema reflection's LayoutInfo and JetIR's type rows
  read the same size…". Its proof case, `Tests/Cases/Reflect/reflection_layout_matches_ir.case`,
  tests only `{U8, Int, U16}`. That struct's C size happens to be a multiple of 8, so the
  mismatch never shows. Packed layout makes it worse: under the IR rule a packed size of
  5 becomes 8, so `[Hdr]` strides, the IPv4 20-byte image (c7) and every byte-exact claim
  in c8 would be wrong.

### 3.3 Loads, stores, atomics, per backend
- IR `Load`/`Store`/`StreamStore` (`Compiler/JetIR/Source/IR.jet:57-79`) carry no
  alignment operand. `CopyBytes` copies raw bytes.
- x64 (`Compiler/JetIR/Source/X64Select.jet`). `ir_x64_memory` (3889-3937) emits plain
  `mov`/`movss`/`movsd`, all of which accept any address. `movnti` is used for
  StreamStore. `movaps` appears only register-to-register (539, 551). `ir_x64_copy_bytes`
  (498-516) copies eight bytes at a time, then single bytes, so it handles any size.
  `ir_x64_atomic` (1781-1834) lowers `load` to a **plain `mov`**, `store` to `xchg`,
  `add` to `lock xadd`, and the rest to `lock cmpxchg`, all on `[base+disp]`. These are
  atomic only because the cell is naturally aligned. A misaligned plain `mov` that crosses
  a cache line can tear. A misaligned `lock` operation is a split lock: it is slow and
  raises #AC when split-lock detection is on.
- Web (`Compiler/JetWeb/Source/Web/Emit.jet:412-417`). `web_mem` always emits alignment
  hint 0, so a misaligned plain load or store is correct. No wasm atomic (`0xfe`) opcode
  is emitted.
- No aarch64 instruction selector exists in the tree. The only aarch64 reference in
  `JetIR`/`JetBackend` is a timing-validator refusal at `Compiler/JetIR/Source/Timing.jet:251`.
  So no shipped backend faults on misaligned plain accesses today. That is a fact about
  the backends, not a guarantee of the language (attack A-4).

### 3.4 Borrow, pin, raw and atomic paths
- Read borrows: `ir_borrow` (`Compiler/JetIR/Source/BuildExpr.jet:9686-9751`) lowers a
  read of any place except a list window to `ir_expr(value)`. For a scalar that is a
  load, which is already a copy. For an Aggregate field it is the interior address, which
  is **not** a copy.
- Write borrows and pins: `ir_place_address` produces the field address.
  `ir_pin_address` (9782-9794) **accepts only Aggregate places**.
- Sema: `sema_call_memory_pin` (`Compiler/JetSema/Source/Sema/Calls/Memory.jet:121-152`)
  accepts any place, including a scalar field. **Probe:** `mem.pin(^h.other)` on a stored
  `U32` field, and `mem.pin(^h.twice)` on a computed `U32` field, both end in "Internal
  compiler error … pin of a U32 place", exit 101. That is an existing I2/I3 violation:
  sema passes a pin that the backend cannot lower. Packed fields would inherit it unless
  sema refuses (gap G-3).
- Raw address: `sema_raw_address_place` (`Memory.jet:98-110`) accepts Field places
  (`*h.field`). A misaligned dereference is caught only at run time, by R0803
  `Jet.MisalignedRawAccess`, and only in dev and hardened builds (`Docs/Spec/spec.md:4578-4588`).
  `mem.address_of` is an inert Int (`CoreSurface.jet:753-755`).
- Atomics: `TYPE_ATOMIC` covers Bool, I32, U32, I64, Int and U64
  (`MathLayout.jet:4-17`). `AtomicWord64`/`AtomicWord32` are listed in
  `Compiler/JetFoundation/Source/Registry/CoreModules.jet:474-495`. An IR Atomic is "ONE
  inline 8-aligned word" (`BuildTypes.jet:774-832`). **Probe:** `#Layout(c) {tag: U8,
  hits: Atomic<U32>}` builds, adds and loads, and reflects as size 16 with `hits@8`.
  Natural layout therefore protects the cell today. A packed struct would not.
- The **existing single choke point** for "this place cannot be lent" is
  `sema_expression_computed_place` / `sema_expression_refuse_computed_place`
  (`Compiler/JetSema/Source/Sema/Expressions/Places.jet:1340-1378`), which produces E0339.
  It is called from write-argument lending (`Calls/Checking.jet:1274`), take (1278), `^place`
  windows (`Places.jet:343`), moves (`Places.jet:273`), assignments
  (`Statements/Assignments.jet:1440`) and write receivers (`Places.jet:1371`). `mem.pin`
  and `*place` do **not** go through it, which is why the computed-pin probe above passes
  sema and then fails in IR.
- Field admission under `#Layout(c)`: `sema_checked_validate_struct_field`
  (`Registration/Checked.jet:2602-2612`) rejects only growable types (E1104). Int, Char
  and Atomic pass, which conflicts with D-JAI-LAYOUT1/D-REPRC1 (gap G-2). The `uninit`
  plain-data predicate `sema_stmt_uninit_plain_data` (`Statements/Bindings.jet:1251-1258`)
  also admits `.Int` and `.Char`, so it cannot be reused unchanged as the packed-field
  predicate.

## 4. Prior art (strongest existing solutions)

| System | Mechanism | What Jet takes / rejects |
|---|---|---|
| Rust `#[repr(packed)]` (Reference, "Type layout — the alignment modifiers"); error E0793 (rustc error index); `core::ptr::{read_unaligned, write_unaligned}`, `&raw const` | Field reads and writes by value are safe. A reference to a misaligned packed field is a hard error (formerly the lint `unaligned_references`). Raw pointers are allowed, but dereferencing them needs the `*_unaligned` API. Packed types cannot hold `AtomicU32` usefully, because a reference to it is E0793. | **Take:** by-value access, refusal of references, judged per field: only fields that are possibly misaligned are refused. Rust treats a field as possibly misaligned when its type alignment exceeds the packed alignment. **Reject:** a new `read_unaligned` operation, which c8 forbids. Jet refuses `*field` instead. |
| Zig `packed struct` and `extern struct`, plus the `align(N)` pointer attribute (Zig Language Reference, "packed struct", "Alignment") | The pointer type carries its alignment. `&pkt.field` has type `*align(1) u32`, which cannot coerce to `*u32`. | The strongest model: alignment is a **type fact on the location**. Jet has no alignment-qualified pointer type and must not add one (I8, c8 "no new operation"). Jet reaches the same soundness by refusing to form the borrow at all. |
| C/C++ `__attribute__((packed))`, `#pragma pack` (GCC manual, "Common Type Attributes"); GCC 9 `-Waddress-of-packed-member`; Clang `-Waddress-of-packed-member` | Taking `&p->field` compiles, and later dereferencing it is undefined behavior on strict-alignment targets. Compilers only warn. | This is the failure mode Jet must not copy. A warning does not make the code sound. |
| Jai `#no_padding` (mapped in `Docs/Audits/jai-parity-2026-10-16.md:45, 314`) | Removes padding and leaves alignment entirely to the programmer. | Spelling inspiration only. It provides no safety model. |
| Swift, Go | No packed structs. Go's `sync/atomic` documents that 64-bit atomics need 64-bit alignment on 32-bit platforms (the "Bugs" note in the package docs). | Confirms atomics need natural alignment on every target. Jet must never place an atomic where that cannot be proven. |
| LLVM `load`/`store` `align` operand (LangRef) | Each memory operation carries its proven alignment, and `align 1` is always legal. Optimizers widen or vectorize only up to the proven alignment. | A single fact on the IR operation is the robust long-term design (G-5). |
| x86: Intel SDM Vol. 3 §8.1.2.2 (split locks) and the Linux `split_lock_detect` docs | Locked operations across a cache line take a bus lock, cost thousands of cycles, and raise #AC when detection is on. Plain unaligned `mov` is architecturally fine but not atomic across a line. | Atomics in packed storage are wrong even on x86. |
| Arm ARMv8-A ARM (B2.5, "Alignment support") | Unaligned LDXR/STXR, LDAR/STLR and LDAXR always fault. LDP/STP and normal accesses fault when SCTLR.A=1 or on Device memory. | Any future aarch64 selector must not assume alignment that the IR cannot prove. |
| WebAssembly core spec, "Memory instructions" (the alignment hint "does not affect semantics"); threads proposal (a misaligned atomic access **traps**) | Plain accesses are correct at any address. Atomics require natural alignment. | Web is already correct for plain accesses. A future wasm-atomics lowering inherits the same refusal. |

## 5. The design

### 5.1 Spelling (ratified form; first-argument align needs a ballot)
- Build `#Layout(c, packed)` and `#Layout(c, packed, align(N))` exactly as D-JAI-LAYOUT1
  states. `StructLayout` gains one case, `CPacked(alignment: Int?)`. An extra case is used
  rather than a flag because every exhaustive match site listed in §7 must decide its
  behavior explicitly.
- c1's `#Layout(packed)` and the "first-argument align" in the card title are owner
  questions (B-1). Until B-1 is answered, first-argument forms keep the E1105 refusal. If
  the owner ratifies them, they become the canonical spelling, and the second-argument
  form is deleted in the same change (greenfield cutover). The two spellings must never
  ship together (I8).

### 5.2 Admissible packed fields (declaration check, sema)
- Admit sized plain data only: `U8`..`U64`, `I8`..`I64`, `IntN`, `F32`/`F64`, `Bool`,
  fixed lists `[T#N]` of admitted types, nested `#Layout(c, packed)` structs, and nested
  `#Layout(c)` structs whose fields are all admitted. Backed enums are admitted once their
  backing width is a layout fact.
- Refuse these, each with a registered code (§5.5): exact `Int` (an owned carrier with
  `jet_rt_int_drop`, refused under D-REPRC1), `Char` (the representation differs: 8 bytes
  in the IR rows and 4 in the facts engine, see G-2), `String`, `List`, `Map`, `Option`,
  `Result`, closures, trait objects, `Shared`, `Pin`, `View*`, pointers, `Atomic<T>`,
  `AtomicWord*`, and `Rel<…>`. The refusal is transitive through nested structs.
- Write the predicate once, as a single "fixed-representation plain data" fact shared by
  packed, `#Layout(c)` field validation and, later, `#Layout(overlay)`. Fold
  `sema_stmt_uninit_plain_data` into it, or justify the difference explicitly.

### 5.3 One placement (I8; repairs #6203 c7)
- Placement must come from one function in `Layout.jet`, used by reflection, IR rows,
  static data, debugger and inspect output alike. That function takes a placement mode
  (`Native | C | CAligned(N) | Packed(N?)`):
  - Packed: each member's effective alignment is 1, the cursor never pads, and
    `size = cursor`. With `align(N)`, alignment is N and `size = align_up(cursor, N)`. The
    ratified ballot says fields stay unpadded but does not say whether the tail is padded
    to N. Rust and Zig pad the tail so that array strides stay aligned; the review
    proposes the same, as criterion G-1b.
  - `ir_struct_members_in` and `ir_struct_size` read that one result. The forced
    alignment of 8 for Aggregate members (`BuildTypes.jet:2992`) and the minimum of 8 in
    `jet_target_layout_aggregate_size` stop applying to `#Layout` types. Non-`#Layout`
    structs keep the native word plan, which is a separate mode of the same function, not
    a second engine.
- Consequences to verify: `[Hdr]` stride equals `Hdr.reflect().layout.size`. CopyBytes
  already handles tail bytes (`X64Select.jet:498-516`). Every IR consumer that assumes
  Aggregate sizes are word multiples must be found by sweep and fixed. The layout fact
  version string must be bumped.

### 5.4 Access semantics for a possibly misaligned location
**Justification rule.** A field location at byte offset `o` inside a container whose
guaranteed alignment is `A` is *justified* at alignment `a` only when `o % a == 0` and
`A % a == 0`, applied recursively up to the root place. A packed struct has `A = 1`, or
`A = N` with `align(N)`. A packed value can sit at any offset: as a list element with
stride = size, or as a member of another packed struct. So every multi-byte field of an
unaligned packed struct is possibly misaligned, and a field of an `align(N)` packed struct
is justified exactly when the rule holds. Sema computes this from layout facts. Codegen
never re-derives it (I3).

| Operation on a possibly misaligned packed field `p.f` | Behavior | Mechanism |
|---|---|---|
| Read `p.f`, `x: p.f`, an argument to an unmarked (read) parameter, a read receiver, interpolation | Value copy | Scalars already load (`ir_borrow` read → `ir_expr`). **Aggregate** fields (nested `#Layout(c)` struct, fixed list) must be copied into an aligned temporary with `CopyBytes` before being lent, as D-JAI-LAYOUT1 requires ("every borrow position takes a copy"). |
| Assign `p.f = v`, compound `p.f += v` | Store by value | Plain unaligned store. No new operation. |
| `^p.f` write argument, `^p.f` window, `ViewMut` of `p.f` or of `p.arr[a..b]`, a `^self` method on `p.f` | **Registered refusal** | Extend the existing choke point (`sema_expression_computed_place`) into a single "place cannot be lent" query with two reasons, `Computed` and `PackedUnjustified`. Every current call site picks up the packed refusal automatically. |
| `mem.pin(^p.f)` | **Registered refusal** | Route `sema_call_memory_pin` through the same query. This also fixes the computed-pin ICE. Scalar pins have no lowering (§3.4), so sema must refuse them in general, as a separate criterion (G-3). |
| `*p.f` (raw, in `#Unsafe`) | **Registered refusal** at compile time | Without a refusal, any `.*` of this pointer is R0803 in dev builds and silently allowed in release, which gives one program two meanings across profiles. Refuse the direct raw-of in sema. `mem.address_of(p.f)` stays legal because it is an inert Int. The refusal covers only this safe-looking path. A pointer forged from that Int inside `#Unsafe`, `mem.Ptr<U32>.from_addr(mem.address_of(p.f))` (S58, `MEM_FROM_ADDR` at `Compiler/JetFoundation/Data/Syntax/CoreSurface.jet:686-688`, an audited gate per `CORE_MEM_GATE_TIERS` at `:832`), still dereferences with an R0803 fault under the alignment sentry and silently otherwise. That is the `#Unsafe` contract (the author asserts alignment), not a safe-code hole, and the spec text must say so (A-6). |
| Atomic, Rel, `AtomicWord*` field | Refused at declaration | D-JAI-LAYOUT1. Transitive, so no atomic operation can reach packed storage. |
| A justified field (control case: `align(4)` packed with `o % 4 == 0`, or the same field under `#Layout(c)`) | Ordinary borrow, pin, view and atomic rules | The aligned control in c8. |
| A whole packed struct `^p`, `mem.pin(^p)`, FFI `^Pkt` | Allowed | Alignment 1 (or N) is exactly what the type claims. Fields reached through that borrow follow this same table. The rule is a property of the place path, not of the syntax that reaches it, so it also covers list elements `xs[i].f`, guard values and pin projections. |

Atomic acceptance against the aligned control: `#Layout(c, packed, align(8))` with an
Atomic field at offset 0 would be justified by the rule, but D-JAI-LAYOUT1 forbids Atomic
fields in **any** packed struct. So the atomic leg of c8 is demonstrated as follows. The
packed declaration is a registered refusal. The control `#Layout(c)` struct with the same
field is accepted and runs the atomic operations. The c8 golden shows both.

### 5.5 Diagnostics (I4)
Four new codes are needed. Each gets what/why/fix text and a UI snapshot:
1. A non-admissible packed field (Int, Char, or an owned or handle type).
2. An Atomic, Rel or AtomicWord field in a packed struct. This could be merged with (1)
   if the text stays specific.
3. A write lend, window, pin or `^self` method on a packed field that cannot be proven
   aligned. The fix text is "Assign the field instead" (ratified wording), and the why
   text names the field's offset and the struct's alignment.
4. A raw `*` of a packed field that cannot be proven aligned.

E1105 keeps its meaning (an unsupported `#Layout` argument). The `Jet.ReservedPackedLayout`
row loses its packed text: rename it or narrow its meaning and wording to the remaining
unsupported forms. Codes are never reused (I4). The `#Layout(double)` design review
(gap G2 there, finding F9) independently found that E1105 today carries two meanings,
"reserved packed" and "unknown variant", and routes that fix to #6520. This one change
narrows `ReservedPackedLayout`/E1105 for both reviews; neither review renames it
separately.

### 5.6 Backends
- Every shipped backend is already correct for misaligned plain accesses: x64 plain `mov`,
  and wasm with hint 0. Nothing in O0, O1, O2 or web needs a new instruction for c8.
- Add `align` to the IR memory operation (`Load`, `Store`, `StreamStore`, `CopyBytes`),
  filled from the same layout facts. The x64 and web backends ignore it today. It becomes
  binding for any optimizer that widens, vectorizes or uses aligned SIMD, for `movnti` /
  StreamStore, and for any future aarch64 selector. Until it exists, a structural guard
  (G-5) must keep StreamStore and any aligned-SIMD form away from packed storage.
- `ir_place_address` and `ir_pin_address` should report an internal error (exit 101) if
  sema ever lets a packed borrow or pin through. That is defense in depth for I2/I3, and
  it is never the user-facing check.

## 6. Every claim attacked

- **A-1. "Read positions are copies already."** True for scalars only. An Aggregate read
  borrow passes the interior address (`ir_borrow` → `ir_expr` of a Field). The design
  requires an explicit aligned copy for aggregate fields. Without it, a nested
  `#Layout(c)` struct at offset 1 reaches callees as a pointer that falsely claims
  alignment 4.
- **A-2. "Refuse only `^`."** Not enough. `mem.pin` and `*` bypass the computed-place
  choke point today, as the probe shows. The query must be wired into pin, raw-of, write
  receivers, arguments, windows and `ViewMut` slices of fixed-list fields. Two more
  paths reach a packed field's storage for writing without a `^` argument: write
  iteration over a fixed-list field of a packed struct (a `^` loop binding over
  `p.arr`; the for-in layout dispatch sits at
  `Compiler/JetSema/Source/Sema/Statements/ForIn.jet:2086`, which the `CPacked` cutover
  already touches), and capture of a packed field into a closure that writes it. Each
  path gets its own refusal UI snapshot.
- **A-3. "`align(N)` makes packed fields aligned."** Only fields with `o % a == 0` are
  aligned. In `#Layout(c, packed, align(8)) {tag: U8, len: U32}`, `len@1` is still
  misaligned. The rule is per field.
- **A-4. "x64 and wasm tolerate misalignment, so nothing is needed."** That tolerance is
  a property of today's backends, not a language guarantee. Atomics already break it:
  an atomic plain-`mov` load can tear across a cache line, `lock` operations split-lock,
  and wasm atomics trap. A future aarch64 target faults on LDXR/LDAR. The language rule
  must be the justification rule, and the backends keep it (G-5).
- **A-5. "Reflection and codegen share one placement."** False today (§3.2, probe). c1,
  c6, c7 and c8 all compare byte-exact sizes, so unification is a precondition, not polish.
- **A-6. "Raw `*` is fine because R0803 catches it."** R0803 runs only in dev and
  hardened builds. In release the same program runs differently, and the refusal comes at
  run time. For the direct `*p.f` path, a compile-time refusal is the only answer
  consistent with I3 and I9 under "no new operation". The claim must stay that narrow:
  `#Unsafe` code can still forge the pointer with
  `mem.Ptr<U32>.from_addr(mem.address_of(p.f))` and dereference it, which faults with
  R0803 under the sentry and runs silently otherwise. That path is outside safe Jet and
  is not refused. The c8 test plan includes it as a case that pins its behavior under
  the sentry, so the boundary is executable rather than implied.
- **A-7. "Admit exact Int: it is one word."** It is an owned carrier with a drop
  (`BuildTypes.jet` Int row, `jet_rt_int_drop`). Copying it byte-wise out of packed
  storage duplicates ownership, which violates I1. D-REPRC1 already refuses it.
- **A-8. "Target-order bytes match the IPv4 wire."** They do not. c8 fixes field bytes to
  target order, while IPv4 is big-endian on the wire. c7's round-trip of the bytes holds
  either way, but the field *values* differ on little-endian targets. The spec must state
  that packed fields are stored in target order and that wire order is the binary
  pattern's job (G-7).
- **A-9. "A golden on x64 proves 'never acquires an unjustified guarantee'."** A run
  cannot prove a negative. The c8 proof is: (i) the UI snapshots for every refusal path,
  (ii) the golden's accepted aligned control, and (iii) a code-review citation that the
  backend emits no alignment-assuming instruction for the packed rows (or, once G-5 lands,
  that those operations carry `align 1`).
- **A-10. "The tiers agree because there is one IR."** O0, O1 and O2 share the x64
  selector, and web has its own emitter. Static data (`#run` constants of packed type) is
  a third writer of the bytes. The golden must include a comptime-built packed constant
  whose bytes are compared, otherwise I9 is untested.

## 7. c8 test plan (feature proof)

Golden `Examples/LowLevel/Layout/PackedAndAlign.jet` with its `.out`. The golden filter is
a substring match on each entry's path (`Compiler/JetTestKit/Source/Exec.jet:67`,
selected over `item.entry.path` in `Kit.jet:991`), so c1's proof filter
`Layout/PackedAndAlign` needs a `Layout/` directory; no such example
exists today (the layout examples are flat files such as
`Examples/LowLevel/LayoutC.jet`). c1 creates the file and c8 extends it, per c8's "extend
the packed packet case". It runs on O0, O1, O2 and web:
- `#Layout(c, packed) Frame: struct { guard_lo: U8, len: U32, guard_hi: U8 }`. Here `len`
  sits one byte past the aligned base. Reflection is compile-time only (a runtime
  `reflect()` call is refused with `Jet.UnknownField`, "compile-time only"), so the test
  binds `FRAME: #run Frame.reflect().layout` and asserts `FRAME.size == 6` and that `len`
  is at offset 1 in that layout.
- Control: `#Layout(c, packed, align(4)) Aligned: struct { len: U32, guard: U8 }`, plus
  `#Layout(c) Plain` with the same field.
- Steps: place `Frame` values inside `[Frame]` (stride 6, so element 1's `len` is at
  absolute offset 7), inside a nested packed struct, and in a `#run` constant. Read `len`
  by value, replace it by assignment and by `+=`, then serialize with a binary pattern or
  byte-building hole. Compare the exact target-order bytes of `len` and confirm that both
  guard bytes are unchanged, for each placement and for the control.
- UI snapshots for each refusal: `^f.len` argument, `^f.len` window, `mem.pin(^f.len)`,
  `*f.len` in `#Unsafe`, a `^self` method on `f.len`, write iteration over a fixed-list
  field of a packed struct, a writing closure capture of a packed field, and
  Atomic/Rel/Int/Char field declarations. The aligned control accepts each one where the
  language supports it.
- A case for the `#Unsafe` forged pointer (A-6):
  `mem.Ptr<U32>.from_addr(mem.address_of(f.len))` dereferenced under the alignment
  sentry stops with R0803. It documents the `#Unsafe` boundary; it is not a safe-code
  refusal.
- Code-review evidence (A-9): cite the x64 and web lowering of the packed rows.

## 8. Gaps → proposed criteria and ballots

These are proposals. Workers do not write to Tower, so the card owner or orchestrator
records them.

- **B-1 (owner ballot):** canonical spelling. Options: (A) keep ratified
  `#Layout(c, packed[, align(N)])` and correct the wording of the c1 and title; (B) ratify
  `#Layout(packed)` and first-argument `align(N)` as the canonical forms and retire the
  second-argument forms; (C) both, which I8 rules out. Trade-off: A matches the ratified
  text and the current parser. B is shorter but contradicts D-PLACE1's placement of
  `align`. Edge cases: `#Layout(align(N))` on a non-C struct, and interaction with
  `columnar`.
- **G-1 (criterion on #6520, prerequisite to c1/c7/c8):** a single placement function
  feeds reflection, IR rows, static data, debugger and inspect for Native, C, CAligned and
  Packed. The proof extends `reflection_layout_matches_ir` with `{U8, U16}`,
  `{Char, U32}`, a packed `{U8, U32}` (size 5) and an `align(N)` case, checked on every
  tier. **G-1b:** tail padding under `packed, align(N)` is defined in the spec, because
  the ratified text is silent.
- **G-1c (regression, attach to #6203 c7):** #6203 c7 is recorded as met, but a probe
  shows `#Layout(c)` reflection and IR disagree. Its proof case does not cover sizes that
  are not word multiples. Cards are never reopened, so this needs a regression criterion
  naming the cause, on whichever card owns layout health.
- **G-2 (criterion or ballot):** `#Layout(c)` currently admits Int, Char and Atomic
  (`Checked.jet:2602-2612`, probe). D-JAI-LAYOUT1 restates D-REPRC1's Int refusal. Whether
  Char is a layout type, and at which width, is an owner question (ballot) because the two
  engines disagree (8 vs 4 bytes).
- **G-3 (criterion, I2):** `mem.pin` of a scalar place (stored or computed) passes sema
  and is an internal compiler error (exit 101, probe). Sema must refuse it with a
  registered diagnostic.
- **G-4 (criterion):** a single "place cannot be lent" query replaces the computed-only
  check, and pin and raw-of are routed through it.
- **G-5 (criterion):** the IR memory operation carries `align`, or a structural guard
  proves that no packed row reaches StreamStore, aligned SIMD or an atomic operation.
- **G-6 (record):** Tower records the epoch as G7. Nothing needs to change unless the
  owner moves it.
- **G-7 (spec criterion):** packed fields are stored in target order. Byte order for the
  wire is handled by binary patterns or holes (c7).

## 9. Binding cutover list

1. `Compiler/JetFoundation/Data/Syntax/PackageFiles.jet:292-317`: drop `(reserved)` from
   `LAYOUT_PACKED`. Add a `Docs/Spec/syntax-decisions.md` entry and regenerate the
   grammars (c3).
2. `Compiler/JetParser/Source/Parser/DeclarationMarkers.jet`: accept `c, packed` and
   `c, packed, align(N)` in `parser_layout_marker_fact` and `parser_layout_grouped_fact`.
   Narrow `parser_layout_struct_bare_argument` and `parser_layout_variant_refusal`
   (first-argument forms stay refused unless B-1 picks B). Update
   `Compiler/JetParser/Tests/LayoutMarker.jet:75-87`.
3. `Compiler/JetFoundation/Source/AST/Items.jet:1114-1118`: add `StructLayout.CPacked`.
   Update every exhaustive match: `JetCodec/Source/SyntaxCodec.jet:2412`,
   `JetSema/.../Liveness.jet:1322`, `Comptime/Reflection.jet:1568-1609`,
   `Registration/Checked.jet:925, 2587-2593, 2642-2659, 3365`,
   `Statements/ForIn.jet:2086`, `Target/Layout.jet:595-598, 1247-1251`,
   `JetIR/Source/BuildTypes.jet:2995`.
4. `Compiler/JetFoundation/Source/Target/Layout.jet` and `Compiler/JetIR/Source/BuildTypes.jet`:
   a single placement function (G-1), and bump the layout fact version.
5. Sema: the admissible-field predicate (§5.2), the lend query (G-4), and new routing for
   `Calls/Memory.jet` pin and raw-of.
6. `Compiler/Prelude/Diagnostics.jet`: the new codes from §5.5, and narrowed
   `ReservedPackedLayout` text (15384-15404). UI snapshots for each.
7. `Tests/UI/layout_c_packed_reserved.*`: delete it, or turn it into the
   first-argument-only refusal. Update `Compiler/JetCLI/Tests/FmtLossless.jet:2038` to
   match. Re-baseline `layout_unknown_variant.*` and `layout_unsupported_variant.*` where
   their text changes.
8. `Docs/Spec/spec.md:1577-1592`: replace the reserved text with the packed semantics,
   the justification rule, the refusal table and the byte order (G-7).
9. `Tests/Cases/Reflect/reflection_layout_matches_ir.case` and its fixture: the extended
   cases from G-1.
10. The golden from §7 plus the c7 IPv4 golden.

## 10. Verdict

**Build, with conditions.** The ratified semantics (by-value access, refused borrows, no
atomics in packed storage) are sound and match the best prior art (Rust E0793, and Zig's
alignment carried on the location) without adding an operation. Today's x64 and web
backends need no new instruction for misaligned plain access.

Three things block an honest c8 closure:
1. Reflection and IR placement disagree today (G-1, G-1c), so no byte-exact packed claim
   can hold.
2. The only lend-refusal choke point does not cover pin or raw-of, and scalar pins already
   cause an ICE (G-3, G-4).
3. The spelling in c1 and the card title is not the ratified one (B-1).

Land G-1 and G-4 before or with c1. Answer B-1 before the parser change.
