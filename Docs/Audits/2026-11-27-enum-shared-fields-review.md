# Design Review: Fields Shared by Every Case of an Enum

- **Date:** 2026-11-27
- **Scope:** Shared fields declared before cases in an `enum` declaration (`Event: enum { at: Time, Click{x: Int, y: Int}, Key{code: Int} }`)
- **Status:** Binding design and cutover plan

---

## 1. Summary

Every case of an `enum` may share a fixed prefix of fields declared at the top of the enum body before the first case or case group:

```jet
Event: enum {
    at: Int,
    source: String{"ui"},
    Click{x: Int, y: Int},
    Key{code: Int},
    Ping,
}
```

Shared fields are stored in the enum heap box immediately after the 8-byte tag word (starting at byte offset `8`) in written declaration order, **before** every case's own payload fields. Because every case shares the exact same prefix layout, reading `e.at` compiles to a **single unconditional load at `base + offset` with zero branches and zero tag checks**, and mutating `e.at = next` or passing `^e.at` compiles to a COW uniqueness guard (`ir_box_make_unique`) followed by a single branchless store/offset at `base + offset`.

---

## 2. Inventory of Existing Enum Sites Across the Compiler

Every place enum representation, parsing, checking, lowering, reflection, derives, and formatting live today:

### 2.1 AST, Facts & Binary Codec (`Compiler/JetFoundation`)
- `Compiler/JetFoundation/Source/AST/Items.jet:1289` (`EnumDef`, `Variant`, `VariantPayload`, `VariantField`) — currently stores `variants`, `groups`, `methods`, `trait_impls`, `derives`, `type_markers`, `serde_markers`, etc., with no shared `fields: [Field]`.
- `Compiler/JetFoundation/Source/Facts/Declarations.jet:195-255` (`TVariant`, `TTypeDefKind.Enum`, `TTypeDef`) — checked type declaration facts; keeping `TTypeDefKind.Enum{variants, methods}` stable and adding `enum_fields: [TField]` on `TTypeDef` avoids churning every unrelated `TTypeDefKind` match arm across the compiler.
- `Compiler/JetFoundation/Source/Facts/SyntaxCodec.jet:5737-5785` (`body_codec_put_enumdef`, `body_codec_get_enumdef`) — binary AST round-trip for `EnumDef`.
- `Compiler/JetFoundation/Source/Target/Layout.jet:710-845` (`jet_target_layout_enum_facts_inner_named`, `jet_target_layout_native_enum_facts`) — native and C-layout enum byte layout facts.

### 2.2 Parser & Formatter (`Compiler/JetParser`)
- `Compiler/JetParser/Source/Parser/Items.jet:2321-2505` (`parser_parse_enum`, `parser_parse_variant_entry`, `parser_parse_variant_payload`) — parses enum body items (`impl`, methods, groups, variants). Currently treats `Name { ... }` exclusively as a variant group and only recognizes `Name(x: Int, y: Int)` for named payloads.
- `Compiler/JetParser/Source/Parser/Expressions.jet:2644-2680` (`parser_parse_variant_args`) — already parses brace-form enum construction (`Event.Click{at: 1, x: 2, y: 3}`, `.Ping{at: 1}`).
- `Compiler/JetParser/Source/Parser/Patterns.jet:780-820` — already parses brace-form enum patterns (`.Click{at, x, y}`, `.Click{x, y, ..}`, `.Ping{at}`).
- `Compiler/JetParser/Source/Formatter/Items.jet:2805-2915` (`jfmt_fmt_enum_group`, `jfmt_fmt_variant_name_and_payload`, `jfmt_enum_entries_at_prefix`) — formats enum declarations, groups, and variants.

### 2.3 Sema: Registration, Validation, Construction, Access, Patterns, Reflection, Derives (`Compiler/JetSema`)
- `Compiler/JetSema/Source/Sema/Scopes.jet:3831-3890` (`SemaScopeEnumShape`, `sema_scope_declaration_enum`) — lightweight enum declaration view used by body checking.
- `Compiler/JetSema/Source/Sema/Registration/Items.jet` — declaration registration (`sema_registration_enum_header`, nominal registration, field/type validation, duplicate field checks, recursive-edge detection).
- `Compiler/JetSema/Source/Sema/Registration/Checked.jet:3267-3335` — builds `TTypeDef` for every enum (must populate `enum_fields: [TField]` using the same field lowering used by structs).
- `Compiler/JetSema/Source/Sema/Registration/EnumNumbers.jet:59-115` — validates `#Layout(U8)` / `#Layout(c)` / `#Specified` numbered enums.
- `Compiler/JetSema/Source/Sema/Calls/Collections.jet:554-575` (`sema_call_set_bits_ready`) — validates bitset-eligible `Set<E>`.
- `Compiler/JetSema/Source/Sema/Expressions/Constructors.jet:1020-1326` (`sema_check_enum_literal`, `sema_expression_enum_constructor_signature`) — type-checks `Event.Click{...}`, `.Click{...}`, `Event.Ping{...}`, default field evaluation, and first-class constructor values.
- `Compiler/JetSema/Source/Sema/Expressions/Places.jet:495-547` (`sema_check_field_access`) and mutable place / assignment checks — resolves `e.field`, visibility (`priv`), generic substitution, mutation (`e.field = v`), and write borrows (`^e.field`).
- `Compiler/JetSema/Source/Sema/Patterns.jet:147, 555-595, 806-852, 922-995` (`sema_pattern_variant_types`, `sema_pattern_payload`, `sema_pattern_place_named_slots`, `sema_pattern_validate_variant`) — validates patterns and feeds `Coverage.jet:130` via `sema_pattern_variant_types` without modifying `Coverage.jet`.
- `Compiler/JetSema/Source/Sema/Comptime/Reflection.jet:1380, 2829, 2908, 3343` (`sema_comptime_reflection_enum_layout`, `sema_comptime_reflection_specialize_enum`, `sema_comptime_reflection_enum_case_info`, `sema_comptime_reflection_enum_type_info`) — comptime `TypeInfo` (`fields`, `cases`, `layout`).
- `Compiler/JetSema/Source/Sema/Registration/Derives.jet:1791, 2338, 2509, 2805, 3009, 3453` (`sema_derive_enum_type_info`, template expansion) and `Compiler/Prelude/Derives.jet` (`Equatable.Derive`, `Comparable.Derive`) — built-in derive expansion.
- `Compiler/JetSema/Source/Sema/Registration/SerdeItems.jet:540, 695, 1630-1950` — `Codable` enum encode/decode generation.

### 2.4 IR Layout, Lowering, Ownership & Codegen (`Compiler/JetIR`)
- `Compiler/JetIR/Source/BuildTypes.jet:580-598` — scalar `Word` vs boxed `Pointer` enum classification.
- `Compiler/JetIR/Source/BuildTypes.jet:2372-2408` — `Display` / `Debug` rendering.
- `Compiler/JetIR/Source/BuildTypes.jet:3130, 3453` — structural `==` and `<=>` comparison.
- `Compiler/JetIR/Source/BuildTypes.jet:4345-4505` (`ir_variant_members`, `ir_variant_members_laid`, `ir_enum_box_size`, `ir_enum_variant_box_size`) — single source of truth for box member offsets and box allocation size.
- `Compiler/JetIR/Source/BuildExpr.jet:1667-1743` (`ir_assign_place`), `2464-2517` (`NodeKind.Field`), `5044-5095` (`ir_place_address_in`), `5600-5643` (variant pattern extraction), `6532-6585` (`ir_enum_value`), `9716-9745` (`ir_comptime_enum`).
- `Compiler/JetIR/Source/BuildOwn.jet:273-282` (`ir_box_shapes`), `353-384` (`ir_debug_variants_of`), `569-661` (`ir_box_unique_helper`, `ir_box_make_unique`), `1172-1222` (`ir_close_part_rows`).
- `Compiler/JetIR/Source/BuildSets.jet:828-847` (`ir_bit_set_def`).
- `Compiler/JetIR/Source/BuildStatic.jet:681-715` (`ir_static_enum`).

---

## 3. Edge Cases & Binding Design Decisions

1. **Declaration order (fields before cases):**
   - Shared fields MUST appear before the first case or case group in the enum body.
   - Any field declaration (`[priv] lower_ident: Type[{default}]`) appearing after a case or case group is rejected at parse time with a crisp diagnostic pointing to the field and instructing the author to move shared fields above the first case.
   - Methods (`name: fn(...)`) and `impl` blocks continue to be parsed anywhere in the enum body as today (a lowercase identifier followed by `:` and `fn` is always a method, never a shared field).

2. **Brace-form named case payloads (`Click{x: Int, y: Int}`) vs variant groups (`Net { Packet(Bytes), Ping }`):**
   - Both `Click{x: Int, y: Int}` and `Click(x: Int, y: Int)` are supported as named case payloads!
   - Disambiguation inside `Name { ... }` is LL(2) and 100% unambiguous: if the first entry inside `{` begins with a lowercase identifier followed by `:` (`x: Int`), it is a named variant payload (`VariantPayload.Named`); if it begins with an uppercase identifier (not followed by `:`), it is a variant group (`EnumGroup`). Empty `{}` after a variant name without fields is rejected with a clear hint to omit `{}`.
   - `jet fmt` preserves canonical formatting and formats enum shared fields cleanly above the first case with a separating blank line when cases follow.

3. **Name collisions:**
   - Duplicate shared field names are rejected (same diagnostic family as duplicate struct fields).
   - A case payload field whose name collides with any shared field name on the same enum is rejected at declaration registration time (e.g. `E0105` / duplicate field error naming both the shared field and the colliding case).

4. **Positional single-payload cases (`Tick(Int)`) on enums with shared fields:**
   - Refused cleanly at declaration registration time with a dedicated diagnostic instructing the author to name the case payload field (`Tick{value: Int}`).
   - Rationale: eliminates every ambiguity across construction (`Event.Tick{at: 1, value: 42}` vs mixed positional/named), pattern matching (`.Tick{at, value}`), Display/Debug (`Tick{at: 1, value: 42}`), and Codable wire encoding.

5. **Unit-only enums with shared fields (`Event: enum { at: Int, Ping, Pong }`):**
   - MUST classify as a **boxed `Pointer` enum** in `BuildTypes.jet:589`, NEVER as a scalar `Word` enum!
   - `ir_enum_value` MUST NOT collapse a unit case of a shared-field enum into a payload-free static singleton (`members.len() > 0` already guards line 6544!).

6. **Numbered / C-layout / Bitset / Effect enums:**
   - `#Layout(U8)` / `#Layout(I32)` / `#Layout(c)` and `#Specified` refuse enums with shared fields (`E1120`, same rule as case payloads — a numbered/C-tag enum has no shared payload header).
   - `Set<E>` bitset representation (`ir_bit_set_def` and `sema_call_set_bits_ready`) refuses enums with shared fields (`E1133`), falling back to ordinary hashed sets.
   - `Effect` enums may not declare shared fields unless supported by effect dispatch (for now reject cleanly if an effect enum declares shared fields).

7. **Defaults and `priv` visibility on shared fields:**
   - Shared fields reuse the exact `Field` AST node and `TField` fact struct, so default expressions (`source: String{"ui"}`) and `priv` / `priv(package)` visibility work identically to struct fields!
   - When constructing `Event.Click{at: 1, x: 2, y: 3}` or `Event.Ping{at: 1}`:
     - Required shared fields and required case fields must each be supplied exactly once.
     - Omitted shared fields with defaults evaluate their default expression (same `sema_expression_struct_field_value` / default-evaluation rules as structs).
     - A unit case on an enum where **every** shared field has a default may be written as either `Event.Ping{}` or bare `Event.Ping` (evaluating all shared field defaults at construction!).
     - Private shared fields cannot be read, mutated, or supplied outside their declaring module/package (same `sema_expression_field_visible` check as structs).

8. **Zero-branch single-load layout & COW value-semantics safety:**
   - Layout in `ir_variant_members_laid` places `definition.enum_fields` starting at byte `8` in written order, followed immediately by `variant.payload` fields (preserving alignment via `jet_target_layout_place(..., 8, false)`).
   - Because `jet_target_layout_place` is prefix-deterministic (offset of member `i` depends ONLY on members `0..<i` and never on members `i+1..`), every shared field `f` has the **exact same fixed byte offset** across every case of the enum!
   - **Read (`e.at`):** `BuildExpr.jet` resolves `ir_enum_shared_member(^m, p, row, args, field.name)` and emits a single `IROp.Load` at `base + member.offset` (plus `ir_end_read_base`). **ZERO branches, ZERO discriminant loads, ZERO switch/if blocks.**
   - **Write (`e.at = val`, `e.at += 1`, `bump(^e.at)`):** Because enum boxes are refcounted with value semantics, mutating a shared field MUST NOT alias a `.copy()` of the enum. Before writing or taking a mutable field address, `BuildExpr.jet` calls `ir_box_make_unique(^m, p, ^b, slot)` (the existing COW helper in `BuildOwn.jet:647`, which is O(1) when refcount == 1 and clones the box via `ir_box_shapes` when refcount > 1), stores the unique box pointer back to the owning slot, and then performs a single branchless `Store` / `Offset` at `boxed + member.offset`.
   - **Recursive / wide shared fields:** `ir_variant_members_laid` already boxes members wider than `JET_TARGET_LAYOUT_VARIANT_INLINE_BYTES` (or recursive edges) into 8-byte wrapper pointers (`member.boxed = true`). `ir_enum_shared_member` uses the identical boxing predicate so read/write/unique handles wide or recursive shared fields identically!

9. **Pattern matching & exhaustiveness:**
   - `sema_pattern_variant_types` in `Patterns.jet:147` prepends substituted shared field types before variant payload types.
   - `Coverage.jet:130` calls `sema_pattern_variant_types`, so exhaustiveness checking (including nested patterns on shared fields) works automatically with **zero edits to `Coverage.jet`**.
   - Named patterns (`.Click{at, x, y}`, `.Click{x, y, ..}`, `.Click{at, ..}`, `.Ping{at}`, `.Ping{..}`) match against `[shared_fields..., variant_fields...]`, enforcing Jet's `..` rule (`E0326` / `E0327`) uniformly.
   - Bare unit patterns (`.Ping`) on an enum with shared fields desugar to wildcards for all shared fields so callers who already read `e.at` outside the `if e == { ... }` do not have to write `.Ping{..}` on every unit arm.

10. **Generics, Reflection, Derives, Display/Debug, Codable, DWARF:**
    - Generic enums (`Envelope<T>: enum { id: Int, Data{value: T}, Empty }`) substitute type parameters into both `enum_fields` and variant payloads in Sema, Reflection (`sema_comptime_reflection_specialize_enum`), and IR (`ir_enum_shared_member` / `ir_variant_members_laid`).
    - Reflection (`T.reflect()`): `TypeInfo.fields` returns the enum's shared `FieldInfo` list (empty when none); `CaseInfo.payload` continues to describe each case's own payload; `TypeInfo.layout` accounts for shared fields at byte `8` ahead of each case's payload.
    - Derives:
      - `Equatable.Derive` compares `target.reflect().fields` (shared fields) directly via `self.#{field} != rhs.#{field}` before matching cases.
      - `Comparable.Derive` orders by variant ordinal first, then `target.reflect().fields` (shared fields), then `left.reflect().fields` (case fields) — matching IR structural `<=>` (`BuildTypes.jet:3453`).
      - `Display` / `Debug` (`BuildTypes.jet:2387`) prints `Click{at: 1, x: 2, y: 3}` and `Ping{at: 1}` via `ir_render_record` whenever `members.len() > 0`.
      - `Codable` (`SerdeItems.jet`): includes shared fields in wire types (`sema_serde_items_enum_wire`) and encode/decode for enums with shared fields.
      - DWARF (`BuildOwn.jet:372`): preserves shared field names on every variant's debug member list.

---

## 4. Binding Cutover List

1. **`JetFoundation` (`AST/Items.jet`, `Facts/Declarations.jet`, `Facts/SyntaxCodec.jet`, `Target/Layout.jet`):**
   - Add `fields: [Field]{[Field]{}}` to `EnumDef` and `enum_fields: [TField]{[TField]{}}` to `TTypeDef`.
   - Update `SyntaxCodec.jet` (`body_codec_put_enumdef` / `body_codec_get_enumdef`).
   - Update `jet_target_layout_native_enum_facts` to prepend shared fields at byte 8.
2. **`JetParser` (`Parser/Items.jet`, `Formatter/Items.jet`):**
   - Parse shared fields before cases (refusing fields after cases) and allow `Case{x: Int, y: Int}` named payloads alongside `Case(x: Int, y: Int)` and `Group { A, B }`.
   - Format enum shared fields cleanly above cases in `Formatter/Items.jet`.
3. **`JetSema` (`Scopes.jet`, `Registration/{Items,Checked,EnumNumbers,Derives,SerdeItems}.jet`, `Prelude/Derives.jet`, `Calls/Collections.jet`, `Expressions/{Constructors,Places}.jet`, `Patterns.jet`, `Comptime/Reflection.jet`):**
   - Lower & validate `EnumDef.fields` (duplicates, collisions with variant fields, positional `.Single` refusal, `#Layout`/`#Specified`/`Set<E>` refusal, `TTypeDef.enum_fields`).
   - Support shared fields in enum construction (with defaults & `priv`), `e.field` read/write/borrow, pattern matching, reflection, and derives.
4. **`JetIR` (`BuildTypes.jet`, `BuildExpr.jet`, `BuildOwn.jet`, `BuildSets.jet`, `BuildStatic.jet`):**
   - Classify enums with `enum_fields.len() > 0` as boxed `Pointer` enums (never scalar `Word`, never bitset).
   - Prepend `definition.enum_fields` in `ir_variant_members_laid`; add `ir_enum_shared_member`.
   - Lower `e.shared_field` reads to a single branchless `IROp.Load`, and writes / `^e.shared_field` to `ir_box_make_unique` + branchless `Store` / `Offset`.
   - Update `BuildTypes.jet:2388` (`Display`/`Debug` for unit cases with shared fields) and `BuildOwn.jet:372` (DWARF).
   - Add an IR unit test proving `e.shared_field` emits a single `Load` with zero `If`/`Switch` branches and zero tag reads.
5. **Golden Example, Spec, Docs & Editor Grammars:**
   - Add executable golden example `Examples/Types/EnumSharedFields.{jet,out}` verified on `-O0`, `-O1`, and `-O2`.
   - Update `Docs/Spec/spec.md`, `Docs/Spec/syntax-decisions.md`, `Compiler/JetFoundation/Data/Syntax/Spellings.jet`, `Compiler/JetCLI/Source/CLI/SyntaxDictionaryData.jet`, and verify editor grammars (`Tools/Editors/TreeSitter/grammar.js`, `Vscode/Syntaxes/jet.tmLanguage.json`, `Zed/languages/jet/highlights.scm`).
