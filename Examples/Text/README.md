# Text

Strings, formatting, Unicode, regular expressions and DSL literals.

Run a lesson from the repository root, for example `jet run Examples/Text/<Lesson>.jet`. Each lesson's expected output sits beside it as `<Lesson>.out`.

## Lessons

- [ASCIICase](ASCIICase.jet) — ASCII case conversion preserves non-ASCII characters.
- [ByteLiterals](ByteLiterals.jet) — Byte text uses the existing `[U8]{"…"}` typed literal.
- [CharacterClasses](CharacterClasses.jet) — Blank, graphic, punctuation and hex-digit tests: ASCII in `core.text.parse`, Unicode in `core.text`; a class is a function value.
- [CharsValue](CharsValue.jet) — `text.chars()` used as a value is a `[Char]` of the string's characters, one per Unicode scalar value, not per byte.
- [ComputedSelectors](ComputedSelectors.jet) — A format selector's number may be any Int expression computed at run time, not only a literal.
- [CutLast](CutLast.jet) — Terminal-boundary string splitting, paired with the existing first-boundary `split_once` operation.
- [DiffContracts](DiffContracts.jet) — `core.text.diff`: the smallest line diff as a GNU patch, strict `apply`, a flagged cost limit and the distance of two names.
- [FormatSelectors](FormatSelectors.jet)
- [HasControl](HasControl.jet)
- [HexBase64](HexBase64.jet) — Hex and base64 encode/decode
- [HexDecodePolicy](HexDecodePolicy.jet) — Hex decoding is strict and does not trim or repair input.
- [HTMLUnescapeStrip](HTMLUnescapeStrip.jet) — Entity decoding preserves literal UTF-8 and leaves unknown entities unchanged.
- [HumanFormat](HumanFormat.jet)
- [PadDisplayWidth](PadDisplayWidth.jet) — Padding counts display columns: wide scalars are two, combining marks none, a wide fill's odd remainder is a space, and `core.text`, `core.text.parse` and the String methods agree.
- [ParseInterpolation](ParseInterpolation.jet) — The same interpolation literal that formats a string can sit in pattern position and match — the fixed text anchors the match, and each `{hole}` binds a name.
- [PrettyInterpolation](PrettyInterpolation.jet) — One expanded formatter for selector and API.
- [RawFences](RawFences.jet) — Backtick fences are ordinary Strings: escapes and holes stay literal, line endings stay in the value, and a longer fence carries backticks.
- [Regex](Regex.jet) — One Unicode VM and Regex/Match surface for free calls and methods, numbered expansion, explicit flags, and character-index spans.
- [RegexSyntax](RegexSyntax.jet)
- [SliceRange](SliceRange.jet)
- [SplitWords](SplitWords.jet) — `core.text.names` (`split_words`, `foreign_words`, `type_name`) splits Jet and foreign identifiers and formats type names through the one naming module.
- [StreamLines](StreamLines.jet)
- [StringAffixPad](StringAffixPad.jet) — `remove_prefix`/`remove_suffix` drop one exact edge (else the text is unchanged); `pad_start`/`pad_end` pad to a width with whole fill units.
- [StringBuilder](StringBuilder.jet) — A changeable String is the one owner of its text: `String.with_capacity(n)`, `push_str`, `push_byte` (U+FFFD for 128 and up) and `clear()` build it in place on every tier and at compile time, and a `trim`/`after`/`before` slice of a local handed back past it needs `.copy()`.
- [StringEditInPlace](StringEditInPlace.jet) — A changeable String or a `^String` parameter is edited in place with method calls on its receiver.
- [StringHash](StringHash.jet) — `s.hash()` is a non-cryptographic U64 of the string's UTF-8 bytes.
- [StringMethodSurface](StringMethodSurface.jet) — The built-in String, Bytes and number method surface: one call per method that the other text examples do not already exercise.
- [StringPolish](StringPolish.jet) — `text.byte_slice(a..<b)` cuts by UTF-8 byte offsets where `slice` counts characters; a bound past the text or inside a character stops. `String.from_byte(b)` makes the one-byte String of an ASCII byte (U+FFFD for 128 and up). `find`/`rfind` return the byte offset as `Int?`, None when absent, and `s.push_str(text)` or `s += text` appends to a changeable String in place.
- [StringParse](StringParse.jet) — String parsing and line splitting for *small in-memory* text only.
- [Strings](Strings.jet)
- [StringTryPush](StringTryPush.jet) — `s.try_push(text)` appends to a String place and reports a refused allocation as an `AllocError` value, which `??` handles at the call.
- [StringLayout](StringLayout.jet) — A String is one 24-byte value on every tier, at compile time too: up to 23 bytes are held in the String itself, a literal names its bytes, and a longer text is a range of a buffer that String alone owns.
- [StringZeroCopySlice](StringZeroCopySlice.jet) — `trim`, `before`, `after`, `byte_slice` and `slice` return a plain String that reads its text's bytes: a view bound to an immutable local copies nothing while it stays in its function, a slice that leaves is its own copy (up to 23 bytes held in the String itself), and editing a slice never touches its source or its other slices.
- [StructuralPrinting](StructuralPrinting.jet) — A struct with no hand-written display shows its fields under `{value:Debug}` with no report, beside a hand-written `Display` or `Debug`, a `#!Debug` type and a `#Redact` field.
- [TemplateRender](TemplateRender.jet) — `core.text.template` parses a data template once and renders it from any `Encode` value: HTML escaping and raw output, text mode, renamed fields, and errors with a span and data path for missing fields, malformed tags and the size, depth, output and step limits.
- [TextCursor](TextCursor.jet) — `text.Cursor` — `take_pattern` reuses the interpolation-literal-as-pattern matcher (typed holes, non-greedy, anchored by literal text) in CONSUME mode: it…
- [TextProducerContracts](TextProducerContracts.jet) — Bytes, scalars, char_indices, graphemes, words, lines and the split family keep byte, scalar and grapheme positions apart; empty separators, zero limits, adjacent and trailing separators, CRLF and invalid UTF-8 have stated results.
- [TextTabsTitle](TextTabsTitle.jet)
- [TruncateBytes](TruncateBytes.jet) — `s.truncate_bytes(n)` keeps at most `n` bytes of a changeable String, cut back to a character boundary, so a byte budget never splits a character and never stops.
- [TypedLiteralRaw](TypedLiteralRaw.jet) — Typed literal bodies own backslashes.
- [UUID](UUID.jet)
- [UnicodeContracts](UnicodeContracts.jet) — Case mapping and folding cover full Unicode (ß, final sigma, İ with the language-neutral default); title and case tests read generated facts over UAX #29 words on every route; normal forms, grapheme/scalar/byte counts, a linear-time regex and the invalid UTF-8 policy.
- [VersionOrder](VersionOrder.jet) — `a.compare_version(b)` is the order of GNU `sort -V`: digit runs compare as numbers, `~` sorts first, and a file suffix only breaks a tie.

## DSL

- [DSL](DSL/DSL/) — A `DSL` type is ordinary nominal data plus one ordinary `DSL` implementation.
- [DSLBoundHoles](DSL/DSLBoundHoles.jet) — A `DSL` type whose holes stay values: `build` assembles the literal from the shape `parse` returned and the encoded holes.
- [DSLNeverRejects](DSL/DSLNeverRejects.jet) — A `DSL` type whose `parse` never reports an error accepts every body.
- [DSLRuntimeHole](DSL/DSLRuntimeHole.jet) — A `DSL` literal whose hole is a run-time value is built when it runs: each hole goes through `encode_hole`.
- [DSLRuntimeHoleStop](DSL/DSLRuntimeHoleStop.jet) — An `encode_hole` that refuses a run-time hole's value stops the program at that literal, so no unchecked Token value can exist.
- [DSLScanEnd](DSL/DSLScanEnd.jet) — A `DSL` type whose body can hold a bare `}` writes `scan_end`; the compiler calls it only when the brace-balanced reading fails to parse.
- [DSLSQL](DSL/DSLSQL.jet) — SQL and HTML are library-defined nominal types with ordinary `DSL` implementations.
- [DSLType](DSL/DSLType.jet) — A `distinct String` `DSL` type needs only `parse`; `Token.from(text)` runs the same `parse` on run-time text.
- [UnifiedDSL](DSL/UnifiedDSL.jet) — Every Core `DSL` head, holes, brace-aware `scan_end`, backtick fences, and user grammar-backed and custom `DSL` types.

## Grammar

- [Ini](Grammar/Ini.jet) — A `Grammar` literal declares a parser: its rules give way to types, and `Ini.parse` reads a document into them or reports the first error by line and column.
- [Calc](Grammar/Calc.jet) — A rule that names itself on the left is an operator rule: its alternatives bind from tightest to loosest, with `<assoc=right>`, prefix and suffix forms.
- [LogLine](Grammar/LogLine.jet) — A log line as a grammar: labeled alternatives become enum cases, an unknown level is refused at its line and column, and tokens read in context keep a keyword-shaped word in the message as text.
- [Heads](Grammar/Heads.jet) — Jet's built-in DSL heads (`SQL`, `HTML`, `Sh`, `URL`, `DateTime`, `Path`, and `Regex`) check their literal bodies before the program runs and type or escape every interpolated hole for its position.

## Unicode

- [Collation](Unicode/Collation.jet) — Dictionary order: `text.collate` is the Unicode default order (UCA with the CLDR root table), which is also English order.
- [StringLenScalars](Unicode/StringLenScalars.jet)
- [TextBoundaries](Unicode/TextBoundaries.jet)
- [TextByteBoundaries](Unicode/TextByteBoundaries.jet)
- [UnicodeText](Unicode/UnicodeText.jet) — core.text — std-only Unicode scalar helpers.
- [UnicodeTextAudit](Unicode/UnicodeTextAudit.jet) — core.text owns Unicode algorithms; String stays small.
