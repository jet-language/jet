# Encoding decisions

Use this record when implementing, reviewing, or documenting Jet's encoding
contracts. It defines the shared `Dyn` and bounded reader/writer model,
then the selected wire formats and decoder policies. Executable names and
carriers are registered in [`Core.rows`](../../Compiler/Prelude/Core.rows)
and sourced from [`Core/Encoding`](../../Core/Encoding/Encoding.jet); the
native raw leaves are in
[`RouteAEncoding.jet`](../../Compiler/JetRuntime/Source/RouteAEncoding.jet)
and source stream policy is in
[`stream.jet`](../../Core/Encoding/Stream.jet). The native file handle
constructors are in
[`FilesStreams.jet`](../../Compiler/JetRuntime/Source/FilesStreams.jet).
Native byte Lists currently use word slots, so their C-ABI boundary narrows or
widens storage rather than transferring one allocation; packed small-scalar List layout is tracked separately
in #4749. Borrowed Object-entry views preserve their original ordered backing
and freeze the input owner through declared return provenance (#4737).
Source handle protocol methods preserve the shipped `IO` effect. They do not
acquire ambient `FS` authority; native file constructors retain their existing
`FS` effect until the holder cutover.
Use the vocabulary in [Jet vocabulary](vocabulary.md). Conformance evidence
lives in [`Tests/Cases/EncodingCorpus/`](../../Tests/Cases/EncodingCorpus/),
[`Tests/Cases/EncodingParity/`](../../Tests/Cases/EncodingParity/), and the
encoding examples under [`Examples/Data`](../../Examples/Data/).

The rules below describe durable contracts and their reasons. Decision IDs are
citations; a narrower decision controls the public surface where it says so.

## Shared value and error model

Use one `Dyn` for untyped values. Its closed variants are `Null`, `Bool`,
`Int`, `Float`, `Number`, `Text`, `Bytes`, `DateTime`, `Array`, and `Object`
(D-INFER-PRIVATE1=A; D-DATATREE-RULES1=A). `Int` owns an exact Jet integer,
including values wider than machine integers; `Number` owns a parsed number's
exact source spelling until a typed read checks the destination's range.
Objects preserve insertion order; duplicate keys are a parse error that names
the key, where it repeats and where it first appears, except under each
DataTree decoder's `parse_allow_duplicates` (JSON, YAML and TOML), which keeps
the later value at the first key's position. Integers and floats
remain distinct. A codec must reject malformed
input instead of fabricating a value. Base64, base32, and hex are scalar byte
helpers, not `Dyn` adapters. This keeps one tree walker and one set of
format adapters while preserving the distinction between text serialization
and byte alphabets.

`Bytes` is public in both constructors and patterns: `Dyn.Bytes([U8]{1})`
constructs a byte payload, and `.Bytes(bytes)` binds that payload as `[U8]`.
Both checkers enforce the same element type and single-payload arity.

`Dyn.DateTime(value)` owns a `ZonedDateTime` payload, as in the original
D-DATATREE-RULES1 constructor contract. `Number` construction remains confined
to the audited private stream helper; TOML transfers validated numeric spelling
through that existing helper instead of exposing a constructor or copying text.

The native carrier retains exact `Number` lexemes for target-directed decoding.
Text-cell decoding is scoped to the typed read; strings use the ordinary `Text`
payload, not a separate `TypedText` variant. Vetted Core internals may borrow
private payloads inside audited `#Raw` regions (#4737). The private Object
entry view borrows the input's ordered backing storage; it neither converts
the Object to a sorted map nor clones its children.
The source-owned testing diff policy shares only the private String byte read
and owned byte-to-text transfer leaves. Its checked Core source identity and
an audited `#Raw` region are both required; this does not grant testing
access to stream I/O or raw `Dyn` carrier leaves.


Use one adapter identity per format for whole-value operations and bounded
reader/writer operations. The streaming formats are JSON, JSONL, CSV, XML,
and CBOR. Reader/writer access is a mode of the same codec, not a second
library; scalar base encoders do not become readers or `Dyn` adapters.
This gives beginners a whole-value path and experts a bounded path without
duplicating parsers, trees, or error rules. (D-ENCSTREAM1=A)

Keep shared carriers in `core.encoding`: `EncodingLimits`, `EncodingError`,
`EncodingCause`, `EncodingFormat`, `EncodingErrorKind`, `DataEvent`, and
`Dyn`. Refer to them through `use encoding: core.encoding`. Keep
format handles and format-only options/events in
`core.encoding.json`, `core.encoding.jsonl`, `core.encoding.csv`,
`core.encoding.xml`, and `core.encoding.cbor`. `FileReader` and `FileWriter`
remain `core.files` types; do not add duplicate re-exports. (D-ENCSTREAM-SURFACE1=A)
The handle-free event, format, cause, error, and limits declarations are ordinary
Jet source nominals in `Core/Encoding/Encoding.jet`. Encoding error Display and
Debug use the shared location ladder: format, kind, byte offset, optional line
and column, optional nonempty path, then reason. Attaching a cause does not
change this rendering. `Dyn` remains the native nominal pending the
ordered Object/public Map representation ruling; its policy uses borrowed
ordered Object leaves rather than replacing the carrier.

Compact and pretty JSON serialization route through their Jet `Encode` wrappers;
the old native serializer dispatcher rows are metadata-only source-owned rows.
The CBOR whole-value rows likewise execute their existing source encoders and
parser. Alphabet decoders already use source ownership, not native dispatcher
aliases. `Tests/Cases/CoreLib/encoding_source_cutover_retains_decoder_vectors_typed_json_and_error_ladder.case`
records focused vectors for these routing contracts.
Untyped `json.decode` is the strict `parse` (#4602): a scalar keeps the JSON
type it was written as, so `"8080"` stays `Dyn.Text`, and there is no lenient
coercion walk and no audit line. Typed `decode<T>` remains the existing
target-directed compiler lowering.

`EncodingLimits` has these fields:

- `buffer_bytes`, `max_depth`, `max_item_bytes`,
  `max_total_bytes: Int?`;
- `max_expansion_depth` and `max_expansion_bytes`.

`EncodingLimits.safe()` is `{buffer_bytes: 65536, max_depth: 256,
max_item_bytes: 16777216, max_total_bytes: None, max_expansion_depth: 32,
max_expansion_bytes: 8388608}`. Legal inclusive ranges are
`4096..16777216` for `buffer_bytes`, `1..4096` for `max_depth`,
`1..1073741824` for `max_item_bytes`, `None` or `0..Int.max` for
`max_total_bytes`, `0..256` for `max_expansion_depth`, and
`0..1073741824` for `max_expansion_bytes`. Validate fields in declaration
order before any I/O. Reject the first invalid field with kind `Limit`, byte
offset `0`, an empty path, and a reason naming the field, value, and range.
Expansion limits apply to XML entities; other codecs retain the fields but do
not consume those budgets, so one limits type serves every adapter.

`max_total_bytes` counts wire bytes. `max_item_bytes` counts decoded bytes
retained for one scalar, record, key, or canonical-object-sort buffer. At
every allocator observation, codec-owned live heap is at most

```text
buffer_bytes + max_item_bytes + max_expansion_bytes
    + (256 * max_depth) + 65536 bytes
```

Codec-owned memory includes parser/writer state, wire buffers, the current
partially decoded item, canonical object-sort storage, and entity-expansion
storage. It excludes consumed file-handle storage and values already returned
to caller ownership. Counting-allocator tests cover adversarial nesting,
items, and entities at every legal limit endpoint. (D-ENCSTREAM-SURFACE1=A)

`EncodingError` contains `format: EncodingFormat`, `kind: EncodingErrorKind`,
`byte_offset: Int`, `line: Int?`, `column: Int?`, `path: String`,
`reason: String`, and `cause: EncodingCause?`. `EncodingCause` is a `Clone`
+ `Eq` snapshot `{kind: String, os_code: Int?, message: String}`. It is not
`IOError` and carries no host handle. `EncodingError` and `EncodingCause`
derive `Clone` and `Eq`; `cause` is `Val` only for kind `IO`, otherwise
`None`, and `cause()` returns that snapshot.

Display exactly as

```text
<Format> <Kind> at byte <offset>[, line <line>, column <column>][, path <path>]: <reason>
```

Omit absent clauses, and keep cause text separate. `byte_offset` is a
zero-based wire-byte offset; textual line and column are one-based; `path` is
the best-known `Dyn` path or empty. Store the first terminal error and
return an equal clone from every later method. Return clean EOF as stable
`None` only after structural validation and trailing-input checks. Runtime
parse failures are Core values, not compiler diagnostics; wrong methods or
argument types reuse existing Core type diagnostics. A new compiler
diagnostic still requires `diagnostics.md` and a UI snapshot under I4.
(I4; D-ENCSTREAM-SURFACE1=A)

### Data tree fixtures

Each format reads its wire categories into these `Dyn` variants, or refuses a
category `Dyn` has no place for as `Unsupported` at its byte, never guessing a
replacement. Typed `decode<T>` of a wire equals `decode<T>` of the `Dyn` tree
that the same wire parses to, for an accepted value and for a refused field
alike. Enum variants use the one `#Codable` shape everywhere: a unit case is its
name, and a payload case is a one-entry object, so `[.Dot, .Circle(3)]` reads
back unchanged through every row. A map typed `[Int: String]` has no wire form
in any format (`Jet.NotSerializable`). (D-DATATREE-RULES1=A)

| Format | Non-string key | Tags and extensions | Bytes | Numbers |
| --- | --- | --- | --- | --- |
| JSON, JSONC | `{1:2}` is `Syntax`: object keys must be strings | none | written as base64 `Text`; `decode<[U8]>` reads it back | `Number` keeps the spelling: `18446744073709551616`, `1.50`, `-0.0`, `1e400` |
| YAML | `1: a` is the text key `"1"` | `!!binary` is `Bytes` | written as `!!binary`, read as `Bytes` | `Number` keeps the spelling |
| TOML | `1 = "a"` is the text key `"1"` | an offset date-time is `DateTime` | written as base64 `Text` | `Number` keeps the spelling, past the 64-bit range too; the typed read checks the range |
| INI | `1 = a` is the text key `"1"` | none | none | every value is `Text` |
| CSV | header cells are text | none | none | every cell is `Text` |
| XML | names are text | none | none | text nodes and attribute values are `Text` |
| CBOR | a non-text key is `Unsupported` | tags 0 and 1 are `DateTime`, bignum tags 2 and 3 are `Int`, any other tag is `Unsupported` | byte string is `Bytes` | `Int` from -2^64 to 2^64 - 1; half, single and double floats are `Float` |
| MessagePack | a non-string key is `Unsupported` | the timestamp extension (-1) is `DateTime`; any other extension is `Unsupported`, read through `msgpack.Extension` | `bin` is `Bytes` | `Int` from -2^63 to 2^64 - 1; `float 32` and `float 64` are `Float` |
| BSON | keys are strings on the wire | UTC datetime is `DateTime`; an ObjectId is `Unsupported`, read through `bson.ObjectID` | binary subtype 0 is `Bytes` | int32 and int64 are `Int`; writing an `Int` outside int64 is `Unsupported` |
| BEVE | an object with integer keys is `Unsupported` | complex numbers, matrices and aligned arrays are `Unsupported` | `[U8]` is a typed `uint8` array, read as an `Array` of `Int` | `Int` up to 128 bits; `float32` and `float64` are `Float` |
| Property list | a non-string dictionary key is `Unsupported` | a UID is `Unsupported`, read through `plist.PlistUID` | `data` is `Bytes` | `Int` from -2^63 to 2^64 - 1; writing an `Int` outside that range is `Unsupported` |
| ETF | a key that is not text is `Unsupported` | atoms are `Text` | binaries are base64 text in the `to_json` view | bignums are exact |

The bounded readers mean what the full decode means. JSON reader events equal
`json.events` of the parsed tree for every category, including numbers: parsed
JSON numbers surface as `DataEvent.Number(String)` keeping their exact validated
spelling across arbitrary chunk splits, and ordinary `json.writer` re-emits
validated `Number` tokens unchanged while canonical JSON and CBOR writers
refuse `Number` as `Unsupported` (D-JSON-READER-NUMBERS1=A). JSONL reader
records equal `jsonl.parse`, CSV reader rows equal `csv.rows`, and byte-mode
XML `xml.reader` -> `xml.writer` matches `xml.parse_bytes` -> `xml.to_bytes`
across UTF-8 and UTF-16 encodings while text-mode `xml.parse` -> `xml.to_string`
keeps decoded semantics and String roundtrip. An element written as one empty
tag has no `element_end` event and no end tag in the tree. CBOR reader events
equal `json.events` of `cbor.parse`. Under identical input, effective limits,
and complete consumption, a malformed input, a truncated input, and a
`max_depth` limit stop the reader and the full decode with the same first wire
failure after the ratified format-to-`EncodingError` projection: the same kind,
byte offset, line and column (for text), path, and reason (a stream may yield a
valid prefix before failing; full parsing returns no partial tree). A typed
projection such as `json.decode<Small>` still checks the whole input, so a
malformed field it does not keep is still an error.
`Examples/Serde/DatatreeLosslessness.jet` holds one fixture for each cell.
(D-ENCSTREAM1=A; D-JSON-READER-NUMBERS1=A)

<a id="d-encstream-surface1--public-streaming-encoding-surface"></a>
## Bounded reader and writer lifecycle

Use synchronous blocking calls for backpressure. `next` reads only until one
item or a terminal state. `write` returns only after accepting the item within
the bound and flushing underlying bytes when needed. No thread, task, channel,
callback, hidden queue, `WouldBlock`, or partial-success status exists. `flush`
pushes bytes but does not validate closure. `finish` consumes the writer on
success or failure, validates closure and flushes. A subsequent use is a
compile error. Dropping an unfinished writer flushes pending output without
validating document completeness. A cleanup failure faults unless the writer
already reported an error. See the
[Bounded buffering law](spec.md#bounded-buffering-law) for the
cross-primitive classification. (D-ENCSTREAM-SURFACE1=A)

Expose codec-native opaque handles. JSON/JSONL/CSV/CBOR reader and writer
structs have private state and derive none of `Codable`, `Copy`, or `Clone`;
XML uses the exact tagged `Dyn` schema in the XML section. Every reader
has the current-signature form

```jet
next: fn(^self) -> Item? encoding.EncodingError!
```

Every writer has

```jet
write: fn(^self, item: Item) encoding.EncodingError!
flush: fn(^self) encoding.EncodingError!
finish: fn(^^self) encoding.EncodingError!
```

`next`, `write` and `flush` edit the handle through `^self`; `finish` takes
ownership through `^^self`. Constructors consume their byte source or
file handle with `^^`. A reader takes any Prelude `Reader` (a `FileReader`, a
socket, or a program's own type); a writer takes any Prelude `Writer` (a
`FileWriter`, a socket, or a program's own type):

```jet
reader<R: Reader>(input: ^^R,
       limits: encoding.EncodingLimits{encoding.EncodingLimits.safe()})
    -> Reader<R> encoding.EncodingError!
writer<W: Writer>(output: ^^W,
       limits: encoding.EncodingLimits{encoding.EncodingLimits.safe()})
    -> Writer<W> encoding.EncodingError!
```

`json.writer` alone adds `canonical: Bool{false}`. Invalid limits or setup I/O
return `EncodingError`; the consumed handle closes by RAII, so a failed
constructor neither leaks nor returns it. (D-MEM1; D-ENCSTREAM-SURFACE1=A)

The format-specific item rules are these:

- JSON reader/writer uses `DataEvent` and accepts exactly one root. CBOR uses
  the same event algebra and rejects tags other than 0 and 1, non-text map
  keys, bignums, and values outside `Dyn` as `Unsupported`, without coercion.
  The event variants are `Null`, `Bool(Bool)`, `Int(Int)`, `Float(Float)`,
  `Number(String)`, `Text(String)`, `Bytes([U8])`, `DateTime(ZonedDateTime)`,
  `ArrayStart`, `ArrayEnd`, `ObjectStart`, `Key(String)`, and `ObjectEnd`.

`Number(String)` preserves exact parsed number spelling in `Dyn`
(D-DATATREE-RULES1=A) and in `json.reader` / `json.reader_allow_duplicates`
(D-JSON-READER-NUMBERS1=A); typed decoding performs numeric conversion only at
the read boundary, without rounding through binary64. Programmatic `Int(Int)`
and `Float(Float)` events remain distinct.
JSON object-colon transitions move the existing top key frame into its next
state before mutating the input cursor; they do not clone a key or grow the
already-reserved frame storage to preserve its path.

- An ordinary (non-canonical) JSON writer accepts `DataEvent.Number(String)` by
  validating the full token against the RFC 8259 number grammar and checking
  `max_item_bytes` and `max_total_bytes` before emitting any separator or
  payload bytes; malformed caller-built text fails with `Syntax`, emits zero
  bytes for the rejected event, and latches as a sticky terminal error (earlier
  accepted events may already have flushed). Canonical JSON
  (`json.writer(..., canonical: true)`) and `cbor.writer` refuse
  `DataEvent.Number(String)` as `Unsupported` with zero bytes emitted; callers
  convert explicitly to `Int` or `Float` at canonical or cross-format
  boundaries. (D-JSON-READER-NUMBERS1=A)
- A JSON writer writes `DataEvent.Bytes` as a standard padded base64 string and
  `DataEvent.DateTime` as its canonical RFC 3339 string, exactly as whole-value
  JSON renders `Dyn.Bytes` and `Dyn.DateTime` (D-INFER-PRIVATE1=A). It rejects a
  `Float` whose value is NaN or positive or negative infinity with kind
  `Unsupported` and reason `JSON cannot encode a non-finite Float`. Validate
  an event before accepting or emitting its bytes; earlier accepted events may
  already have flushed. Canonical and noncanonical JSON use this same
  rejection rule. Canonical JSON buffers and sorts each object within
  `max_item_bytes`.
  JSON projections of compile-time values obey the same non-finite rejection
  rule. Their object keys must be text; non-text map keys are `Unsupported`,
  never stringified. Characters use JSON string quoting, including lowercase
  `\u00xx` escapes for C0 controls without a short JSON escape.
- JSONL readers return `Dyn?`, writers accept `Dyn`, and each
  non-empty record contains one complete value.
- CSV readers return `CSVRow?`, writers accept `[String]`, and each record
  follows RFC 4180, including quoted newlines. `CSVRow` has `fields: [String]`
  and the one-based physical opening `line`. Delimiter, `header`, and
  `skip_blank` options have the same defaults and semantics as
  `core.encoding.csv.rows`.
- XML readers and writers use the XML event/node algebra, item type,
  lexical-preservation law, expanded names, parse/render options, and
  field-by-field `XMLError` projection below. Safe parse options never open
  external identifiers, expand only an explicit in-memory map, and charge
  shared expansion budgets. Chunk boundaries cannot change events or errors.
  Collecting events reconstructs the structurally equal whole tree; lexical
  evidence belongs only to the XML fields below.
  XML parsing, projection, rendering, canonicalization, and reader policy are
  authored in Jet and share compiler-private `xml_engine` / `xml_kernel`
  source parts. The reader's only input operation is its `Reader`'s
  `read_into`: one read into the reader's buffer, with no retry; EOF and IO
  errors add nothing to the buffer.
  XML coordinates distinguish UTF-8 byte offsets from scalar-based columns.
```jet
use {
    encoding: core.encoding
    json: core.encoding.json
    files: core.files
}

run: fn() (EncodingError | IOError)! {
    input: files.open("catalog.json") !! return
    reader: json.reader(input, limits: encoding.EncodingLimits.safe()) !! return
    loop event in reader {
        if event == .Key("item") { print("item") }
    }
}
```


The public names are new, while `json.events(Dyn)` remains the existing
String-path transcript. Pull events exist only through `json.reader` and use
`DataEvent`; renaming `json.events` or changing its return type requires an
edition-migration decision with source rewrite, a deprecation window, and
old-edition behavior. A return-type-only overload is not allowed because I8
requires one unambiguous call. Reader and writer types are non-Codable state
handles and cannot be copied. `EncodingFormat` is exhaustive in v1: adding a
format variant is source-breaking for exhaustive matches and requires an
edition-migration decision plus a generated rewrite, while adding
format-specific handles alone does not change the enum. `DataEvent` changes
only when an owner decision changes `Dyn`. The beginner path remains
whole-value calls; the expert path makes ownership, event types, offsets,
namespace/entity rules, limits, flush/finish, deterministic output, and
backpressure explicit; both paths share one parser, tree, error law, and event
algebra. (I8; D-ENCSTREAM-SURFACE1=A)

## XML representation and security

Represent XML as one lossless namespace-aware ordinary `Dyn`, not an
`XmlDocument` or `XMLEvent` type. Use XML 1.0 Fifth Edition and Namespaces in
XML 1.0 as the floor. `parse(String)` accepts Unicode text whose declaration
is absent or names UTF-8; its identity guarantee is `String` equality, not
original file bytes. `parse_bytes([U8])` recognizes UTF-8, UTF-8 BOM,
UTF-16LE BOM, and UTF-16BE BOM, validates an XML declaration against the
detected encoding, and rejects every other encoding with `XMLError`.

Preserve an unchanged source byte sequence from `to_bytes` when every token is
unchanged and the requested encoding/BOM equals the detected input
encoding/BOM. If that pair still matches but tokens changed, reuse each
unchanged valid raw-byte token independently and render each changed or
constructed token in the same encoding; do not buffer a subtree or whole
document. If the output encoding/BOM differs, reuse no raw byte token and
transcode every token consistently. Forbid mixed-encoding concatenation. A
parser never opens files, URLs, sockets, catalogs, external subsets, or
system/public identifiers. (D-ENCXML1=A)

Validate and decode predefined and numeric references. Declared general
references default to `Preserve`; `Reject` refuses them; `Resolve(values:
[String:String])` expands only names in the explicit in-memory map as
character data. Never reparse replacement strings as XML markup: `<`, `>`,
`&`, quotes, and entity-looking text stay characters and render escaped.
Internal declaration replacement text remains inert preservation data.
Parameter entities, external parsed entities, and replacement-text markup
expansion are `Unsupported`; cycles and limits still reject. External
identifiers remain inert data.

`xml.XMLParseOptions` owns entity policy and `xml.XMLLimits` owns
`max_depth`, `max_nodes`, `max_attributes_per_element`, `max_name_bytes`,
`max_text_bytes`, `max_entity_declarations`, `max_entity_depth`, and
`max_entity_replacement_bytes`. `safe()` supplies the versioned defaults.
Exceeding a limit is an error, never truncation. (D-ENCXML1=A)

Use `XMLName{raw, prefix, local, namespace_uri}` and ordered
`XMLNamespace{prefix, namespace_uri, quote, lexical}`. Default namespaces
apply to elements, never unprefixed attributes. Validate `xml`/`xmlns`
bindings and duplicate expanded attributes. A Clark key is `local` for no
namespace and `{namespace_uri}local` otherwise. Codable projection uses child
Clark keys and attribute keys prefixed with `@`.

An element has simple content exactly when every child is text, CDATA, or a
resolved `entity_ref`; concatenate decoded character values into `$text`
(`$text: ""` for empty content) and omit `$content`. Otherwise it has mixed
content: omit `$text` and set `$content` to the exact `Dyn.Array` of every
tagged child in encounter order, including text-like nodes. Repeated child
Clark keys become arrays in encounter order only in ordinary child-key
projection; never regroup `$content`. XML names cannot begin with `@`, `$`, or
`{`, so control keys do not collide. Existing `#Rename("key")` and
`#Codable(unknown: .Deny)` apply. (D-ENCXML1=A)

`XMLError` is exactly

```text
XMLError{
    kind: XMLReason,
    byte_offset: Int?,
    line: Int?,
    column: Int?,
    path: String,
    reason: String,
}
```

`XMLReason` is the closed enum `InvalidEncoding`, `Malformed`,
`MismatchedTag`, `InvalidName`, `Namespace`, `DuplicateAttribute`, `Entity`,
`EntityCycle`, `Limit`, `Canonicalization`, `Shape`, and `Unsupported`.
For source-backed errors, `byte_offset` is the zero-based original offset for
`parse_bytes` or UTF-8 offset for `parse`; line and column are one-based
Unicode-scalar positions. Constructed/source-less validation, shape,
rendering, and canonicalization errors use `None` for all three locations,
not a colliding numeric sentinel. `path` remains the best-known Clark-name or
index path. `parse`, `parse_bytes`, `parse_with`, `canonical`, `decode`, and
event folding return `Result`; they do not emit diagnostics or partial trees.
Diagnostic codes and CLI rendering are downstream gates. (D-ENCXML1=A)

Keep lexical evidence token-local. `XMLLexical` is the ordinary `Dyn`
object `{raw_text: Text|Null, raw_bytes: Array<Int>|Null, semantic: Dyn}`.
Validate every `raw_bytes` integer in `0..255`; parsed input has exactly one
non-`Null` raw field, while constructed tokens have both raw fields `Null`.
`semantic` is the lexical-free semantic value of that token. Element nodes
carry `open_lexical` and `close_lexical` separately; empty-element syntax has
both fields `Null`. Document whitespace, text, CDATA, comment, processing
instruction, declaration, doctype, entity reference, attribute, and namespace
nodes carry only their own token lexical evidence.

A token slice is valid only when its current lexical-free token value deeply
equals `semantic`. Editing a token invalidates only that token; a parent has no
subtree raw slice. `to_string` may concatenate valid `raw_text` tokens with
recursively rendered Unicode children. `to_bytes` may reuse each valid
`raw_bytes` token independently when selected encoding/BOM matches the source;
a changed token is rendered in that encoding while neighboring valid tokens
remain reusable. If selected encoding/BOM differs, render/transcode every
token and reuse no raw bytes. An `element_start` event can therefore emit
complete opening-token evidence immediately and `element_end` can emit
complete closing-token evidence without subtree buffering. Ignore false
snapshots and raw slices; untouched parse-render identity remains exact.
(D-ENCXML1=A)

Canonicalize the resolved semantic infoset, never lexical slices. `xml.XMLCanonical`
configures `xml.canonical`; `Inclusive11` means W3C Canonical XML 1.1 and
`Exclusive10` means W3C Exclusive XML Canonicalization 1.0. `comments` selects
the standard with-comments or without-comments form; `inclusive_prefixes` is
legal only for `Exclusive10`. Canonicalize the whole document, not arbitrary
node sets or XML Signature transforms. Emit UTF-8 with LF line endings and no
BOM, XML declaration, or DOCTYPE. Expand empty elements; turn entity and
character references into characters; sort namespace declarations and
attributes exactly by the selected W3C algorithm; and follow that algorithm's
escaping and whitespace normalization. An unresolved entity, a relative
namespace URI forbidden by the selected standard, or a non-document root
returns `XMLError`. (D-ENCXML1=A)

The beginner path uses `xml.parse`, `xml.to_string`, `xml.decode<T>`, safe
limits, preserved entities, and ordinary local names without namespace or DTD
ceremony. The expert path audits expanded names, exact byte encoding, lexical
evidence, explicit entity resolution, limits, events, C14N mode, comments, and
inclusive prefixes. Helpers and Codable remain views over the same tagged
tree and events, not another tree. (D-ENCXML1=A)


## XML nodes, events, limits, and byte reuse

Use these reader events in document order:
`document_start`, `declaration`, `document_whitespace`, `doctype`,
`element_start`, `text`, `cdata`, `entity_ref`, `comment`,
`processing_instruction`, `element_end`, and `document_end`.
`element_start` carries the name, ordered namespaces, ordered attributes,
`empty_style`, and opening-token lexical evidence only. `element_end` carries
the name and closing-token lexical evidence only. Document whitespace and leaf
events carry only their token-local fields. Events preserve order without
subtree buffering. Folding a complete sequence yields the exact whole-tree
semantic `Dyn`; unfolding that tree yields the same semantic events. Raw
chunks carry the same `XMLLexical` evidence and limits; no separate event
representation exists.

The reader and writer use current Jet signatures:

```jet
xml.XMLReader.next(^self) -> encoding.Dyn? encoding.EncodingError!
xml.XMLWriter.write(^self, item: encoding.Dyn) encoding.EncodingError!
```

The reader returns events in source order. The writer validates one complete
event before accepting it, enforces document/declaration/doctype/element
state, and emits no bytes for a rejected item; `flush` and `finish` follow the
shared lifecycle law. Folding starts at `document_start`, turns declaration,
doctype, and leaf events into their `$xml` node forms, nests
`element_start` through its matching `element_end` (or closes an empty event
immediately), and finishes only at `document_end`, yielding the whole-value
document object. Unfolding performs the inverse key-for-key projection. For
every valid whole tree, `fold(unfold(tree))` is deep-equal including order and
lexical evidence; for every valid complete event sequence,
`unfold(fold(events))` is event-for-event deep-equal. Invalid order, duplicate
document events, post-end input, mismatched end names, or incomplete finish
returns `State` for writer state misuse and `Syntax` or `Truncated` for reader
wire failures under the shared projection law. (D-ENCSTREAM-SURFACE1=A;
D-ENCXML1=A)

Project XML reader/writer failures field by field. Reader/writer I/O bypasses
`XMLReason` and produces `EncodingErrorKind.IO` with a populated handle-free
`EncodingCause`; every `XMLReason` projection has `cause: None`.
`InvalidEncoding` maps to `Syntax`. `Malformed` maps to `Truncated` only when
clean underlying EOF occurs before required XML closure; otherwise it maps to
`Syntax`. `MismatchedTag`, `InvalidName`, `Namespace`, `DuplicateAttribute`,
`Entity`, and `Shape` map to `Syntax`; `EntityCycle` and `Limit` map to
`Limit`; `Canonicalization` and `Unsupported` map to `Unsupported`. The
projected format is XML, and path and reason copy unchanged. A present
`XMLError.byte_offset` copies unchanged; an absent offset maps to shared
`EncodingError.byte_offset` zero while line and column remain `None`; present
line and column copy unchanged. (D-ENCXML1=A; D-ENCSTREAM-SURFACE1=A)

XML optional-text projection makes one owned copy of a borrowed optional before
moving its payload into `Dyn.Text`; an absent value remains `Dyn.Null`. Token
encoding snapshots each scalar before an error can mutate the lexer, then
reacquires that unit's raw bytes instead of retaining a view across the error.

Public XML values use only `encoding.Dyn` variants `Null`, `Bool`, `Int`,
`Text`, `Array`, and `Object`. Encode byte sequences inside the XML schema as
`Dyn.Array<Int>` with each integer in `0..255`; a `Dyn.Float`, `Dyn.Bytes`, or
`Dyn.DateTime` anywhere in an XML tree is outside the schema and rejects. Every
object has exactly its listed keys, every listed key is required even when its
value is `Null`, and unknown or missing keys reject. `XMLName` is
`{raw:Text,prefix:Text|Null,local:Text,namespace_uri:Text|Null}`.
`XMLLexical` is
`{raw_text:Text|Null,raw_bytes:Dyn.Array<Int>|Null,semantic:Dyn}`.
`$xml` is text with these closed values: `document`,
`document_whitespace`, `declaration`, `doctype`, `element`, `namespace`,
`attribute`, `text`, `cdata`, `entity_ref`, `comment`, and
`processing_instruction`.

The complete node schemas are:

```text
 document {$xml:"document",encoding:Text|Null,bom:Dyn.Array<Int>,children:Dyn.Array<Dyn>}
 document_whitespace {$xml:"document_whitespace",value:Text,lexical:XMLLexical}
 declaration {$xml:"declaration",version:Text,encoding:Text|Null,standalone:Bool|Null,lexical:XMLLexical}
 doctype {$xml:"doctype",name:Text,public_id:Text|Null,system_id:Text|Null,internal_subset:Text|Null,lexical:XMLLexical}
 element {$xml:"element",name:XMLName,namespaces:Dyn.Array<Dyn>,attributes:Dyn.Array<Dyn>,children:Dyn.Array<Dyn>,empty_style:Text,open_lexical:XMLLexical,close_lexical:XMLLexical|Null}
 namespace {$xml:"namespace",prefix:Text|Null,namespace_uri:Text,quote:Text,lexical:XMLLexical}
 attribute {$xml:"attribute",name:XMLName,parts:Dyn.Array<Dyn>,normalized_value:Text|Null,quote:Text,lexical:XMLLexical}
 text {$xml:"text",value:Text,lexical:XMLLexical}
 cdata {$xml:"cdata",value:Text,lexical:XMLLexical}
 entity_ref {$xml:"entity_ref",name:Text,resolved_value:Text|Null,lexical:XMLLexical}
 comment {$xml:"comment",value:Text,lexical:XMLLexical}
 processing_instruction {$xml:"processing_instruction",target:Text,value:Text,lexical:XMLLexical}
```

Document children preserve every token in order. They may contain document
whitespace, comments, or processing instructions before or after the root;
they have at most one declaration before every other child, except leading
document whitespace is forbidden before a declaration; at most one doctype
follows the declaration and precedes the root; and exactly one root element
exists. No other node tag is legal there. Document whitespace is legal only as
a document child outside the root, and its value contains one or more XML S
scalars from U+0020, U+0009, U+000D, and U+000A. It preserves prolog and
epilog spacing and trailing newlines. Element `namespaces` contains only
namespace nodes, `attributes` only attribute nodes, and `children` only
element, text, CDATA, entity-reference, comment, and processing-instruction
nodes. `empty_style` is exactly `"empty"` or `"explicit"`: an empty element
has no children, `close_lexical: Null`, and one empty-element opening token;
an explicit element has non-`Null` `close_lexical`. `quote` is exactly
`"single"` or `"double"`. Attribute parts contain only text or entity-reference
nodes. `normalized_value` is `Null` exactly when any entity-reference part is
unresolved; otherwise it is the concatenation of text values and resolved
entity values after XML 1.0 attribute whitespace normalization. A `Null`
namespace prefix denotes the default declaration. Validate XML names,
namespaces, document order, comments, CDATA, processing instructions,
doctypes, entities, encoding/BOM, and limits according to the security law;
reject rather than repair. (D-ENCXML1=A)

This nested shape makes parent/child inspection and Codable projection direct
while preserving order and token-local evidence without subtree buffering.
The lossy `{name, attrs, children, text}` shape is not accepted; no
compatibility alias retains it, and no compiler dependency or external crate
is part of this contract. The node algebra, helper signatures, ownership and
backpressure, diagnostic projection, conformance corpus, canonicalization
vectors, and manual-tree migration use the laws above. (D-ENCXML1=A)


For a parsed token, exactly one of `raw_text` and `raw_bytes` is non-`Null`;
for a constructed token, both are `Null`. `raw_bytes` members are integers
`0..255`. `semantic` is deeply equal to the exact lexical-free payload:
declaration, doctype, namespace, attribute, document whitespace, and leaves
use their object without lexical evidence; an element opening uses
`{name,namespaces,attributes,empty_style}`; an element closing uses `{name}`;
and document start uses `{encoding,bom}`. Remove nested lexical fields
recursively before comparison. A malformed lexical object, two raw forms,
an out-of-range byte, a wrong semantic key/type, or an unequal snapshot is not
trusted: deterministic rendering proceeds from semantic fields. Canonical
output always ignores raw forms, so a stale raw value cannot override an edit.
(D-ENCXML1=A)

The public event item is exactly `encoding.Dyn`; do not add an `XMLEvent`
type or a `Dyn` variant. Every event is an object with exactly its listed
required keys and no extras. `$xml_event` has these closed values and payloads:

```text
 document_start {$xml_event:"document_start",encoding:Text|Null,bom:Dyn.Array<Int>}
 document_whitespace {$xml_event:"document_whitespace",value:Text,lexical:XMLLexical}
 declaration {$xml_event:"declaration",version:Text,encoding:Text|Null,standalone:Bool|Null,lexical:XMLLexical}
 doctype {$xml_event:"doctype",name:Text,public_id:Text|Null,system_id:Text|Null,internal_subset:Text|Null,lexical:XMLLexical}
 element_start {$xml_event:"element_start",name:XMLName,namespaces:Dyn.Array<Dyn>,attributes:Dyn.Array<Dyn>,empty_style:Text,open_lexical:XMLLexical}
 text {$xml_event:"text",value:Text,lexical:XMLLexical}
 cdata {$xml_event:"cdata",value:Text,lexical:XMLLexical}
 entity_ref {$xml_event:"entity_ref",name:Text,resolved_value:Text|Null,lexical:XMLLexical}
 comment {$xml_event:"comment",value:Text,lexical:XMLLexical}
 processing_instruction {$xml_event:"processing_instruction",target:Text,value:Text,lexical:XMLLexical}
 element_end {$xml_event:"element_end",name:XMLName,close_lexical:XMLLexical}
 document_end {$xml_event:"document_end"}
```

Namespace/attribute arrays and enum values obey the same closed node laws. An
empty element emits `element_start` with `empty_style: "empty"` and no
`element_end`; explicit syntax emits a matching `element_end`. The writer
accepts exactly one `document_start`; an optional declaration; an optional
doctype; one root with a LIFO stack of expanded names; XML-legal document
whitespace, comments, and processing instructions; matching explicit ends;
and one `document_end` only after the stack closes. It then rejects every
further item. Reject wrong keys, types, or tags; illegal child classes;
duplicate or out-of-order declaration, doctype, root, or end events;
empty-style ends; mismatched expanded names; post-end items; and `finish`
before `document_end`. Object-shape/content errors are `Syntax`; call-order
errors are `State`. Folding and unfolding replace
`$xml_event` with the corresponding `$xml` form and preserve order and
lexical evidence. (D-ENCXML1=A)

`XMLLimits` is exactly

```text
{max_depth:Int,max_nodes:Int,max_attributes_per_element:Int,
 max_name_bytes:Int,max_text_bytes:Int,max_entity_declarations:Int,
 max_entity_depth:Int,max_entity_replacement_bytes:Int}
```

`XMLLimits.safe()` is
`{max_depth:256,max_nodes:1000000,max_attributes_per_element:1024,
max_name_bytes:4096,max_text_bytes:16777216,max_entity_declarations:1024,
max_entity_depth:32,max_entity_replacement_bytes:8388608}`. Legal inclusive
ranges, in declaration order, are `1..4096`, `1..1000000000`, `0..1000000`,
`1..1048576`, `0..1073741824`, `0..1000000`, `0..256`, and
`0..1073741824`. Require `max_entity_depth <= max_depth` and
`max_entity_replacement_bytes <= max_text_bytes`. Validate declaration-order
fields and then the first failing cross-field pair before I/O. Count decoded
UTF-8 bytes for byte limits, and count nodes, attributes, and entities as
exact nonnegative integers. Use arbitrary-precision nonnegative arithmetic
for counters and prospective additions; a crossing returns `Limit` before
retaining the item, allocating, or truncating. (D-ENCXML1=A)

Use these reader and writer constructors:

```jet
xml.reader<R: Reader>(input: ^^R,
           limits: encoding.EncodingLimits{encoding.EncodingLimits.safe()},
           xml: xml.XMLParseOptions{xml.XMLParseOptions.safe()})
    -> xml.XMLReader<R> encoding.EncodingError!
xml.writer<W: Writer>(output: ^^W,
           limits: encoding.EncodingLimits{encoding.EncodingLimits.safe()},
           xml: xml.XMLRenderOptions{xml.XMLRenderOptions.safe()})
    -> xml.XMLWriter<W> encoding.EncodingError!
```

`xml.XMLParseOptions` is
`{entities: xml.XMLEntityPolicy = .Preserve,
limits: xml.XMLLimits{xml.XMLLimits.safe()}}`. `XMLEntityPolicy` is
`.Preserve`, `.Reject`, or `.Resolve([String:String])`. `xml.XMLRenderOptions`
is `{encoding: xml.XMLEncoding = .UTF8,
lexical: xml.XMLLexicalPolicy = .PreserveValid}`. `XMLEncoding` is `.UTF8`,
`.UTF8BOM`, `.UTF16LE`, or `.UTF16BE`; `XMLLexicalPolicy` is `.PreserveValid`
or `.Deterministic`. Canonicalization remains the separate
`xml.canonical(..., xml.XMLCanonical)` operation, not a writer option.
Validate shared `EncodingLimits` in field order, then XML limits in their
field order, then entity-map keys/values or render enums. The first failure
wins and projects through `EncodingError`. (D-ENCSTREAM-SURFACE1=A;
D-ENCXML1=A)

Both limit objects remain active; neither silently overrides the other. The
effective depth ceiling is
`min(encoding.max_depth, xml.max_depth)`. Wire buffering and total input use
`encoding.buffer_bytes` and `max_total_bytes`. One retained event/tree item
and canonical-sort storage use `encoding.max_item_bytes`. Element, node, name,
text, attribute, and declaration counts use their XML fields. Entity expansion
uses
`min(encoding.max_expansion_depth, xml.max_entity_depth)` and
`min(encoding.max_expansion_bytes, xml.max_entity_replacement_bytes)`;
`max_entity_declarations` remains XML-only. Crossing either contributing
bound reports `Limit` naming the actual bound first crossed. The allocator
ceiling is the shared encoding ceiling; XML limits may reduce work but never
enlarge it. Whole-value `parse_with` applies XML limits alone because it has
no reader `EncodingLimits`; a reader applies both.

Reader emits one `document_whitespace` event per maximal contiguous XML S
sequence outside the root. Do not coalesce across a comment, processing
instruction, declaration, doctype, or root boundary. Fold maps it key-for-key
to the node and unfold maps each node back one-for-one, preserving prolog and
epilog spaces, CR/LF spelling, and a final newline. Reject it inside an
element, before a declaration, or after `document_end`. `to_string` and
`to_bytes` render its value exactly when lexical evidence is valid; otherwise
render the validated XML S value. Canonicalization discards document
whitespace outside the document element as required by the selected C14N
standard. (D-ENCXML1=A)

`parse_bytes` records one source encoding and BOM in the document's
`encoding`/`bom`. The renderer chooses reuse from those two bounded facts and
each token snapshot; it never scans or buffers the whole document. Reuse is
allowed only when `XMLRenderOptions` encoding/BOM exactly matches the source.
A valid unchanged token writes raw bytes directly; a changed or constructed
token writes deterministic bytes in the selected encoding, with memory bounded
by the active reader/writer buffer plus one token/item. If encoding/BOM differs,
transcode every token and ignore raw bytes. A declaration with `encoding: Null`
is legal for every supported encoding/BOM. A non-`Null` encoding must
case-insensitively name the selected family (UTF-8 or UTF-16); deterministic
rendering uses canonical `UTF-8` or `UTF-16`, and a conflict returns
`InvalidEncoding` before any bytes, even with raw evidence. Untouched
`parse_bytes` plus matching render options is byte-for-byte identical,
including document whitespace; token-local edits preserve unchanged-token
bytes without whole-document buffering. (D-ENCXML1=A)

`max_nodes` counts each accepted `$xml` object in the folded tree: document,
declaration, document whitespace, doctype, element, namespace, attribute,
text, CDATA, entity reference, comment, and processing instruction.
`XMLName` and `XMLLexical` helper objects are not nodes. In streaming,
`document_start` accounts for the document node; declaration, document
whitespace, doctype, `element_start`, and leaf events account for their node
plus namespaces and attributes carried by `element_start`; `element_end` and
`document_end` add zero. Check each prospective increment before retaining or
emitting the event.

`max_depth` counts element nesting only: document is depth 0, the root is
depth 1, each child is parent depth plus one, and non-elements do not change
depth. `max_attributes_per_element` counts attribute nodes and excludes
namespace declarations. `max_name_bytes` applies separately to the UTF-8
length of every non-`Null` `XMLName` `raw`, `prefix`, `local`, and
`namespace_uri`; declaration version/encoding, doctype name/public/system
identifiers, namespace prefix/URI, entity name, and processing-instruction
target each receive their own check. No concatenated or normalized form may
bypass a component check.

`max_text_bytes` is both a per-field and whole-document ceiling. Count UTF-8
bytes for document whitespace; text, CDATA, and comment values; processing-
instruction values; doctype internal subsets; attribute text parts and
resolved entity values; and every other free-text payload not governed by
`max_name_bytes`. Do not double-count `normalized_value`, lexical
raw/snapshot fields, or a resolved value repeated in `normalized_value`. Each
field must fit the limit, and arbitrary-precision cumulative document bytes
must also fit.

`max_entity_declarations` counts general and parameter declarations in the
internal subset, even when policy later rejects use. `max_entity_depth` counts
the root replacement at depth 1 and each recursive replacement at its parent
depth plus one; preserved or unresolved references consume depth 0.
`max_entity_replacement_bytes` is both per-replacement and cumulative: each
decoded replacement length and the arbitrary-precision sum of materialized
replacement bytes in one parse must fit. Charge repeated expansion each time
it is materialized; do not charge rejected or preserved inert text. Every
counter uses prospective arbitrary-precision addition and returns `Limit`
before allocation or retention on a crossing. (D-ENCXML1=A)

## XML helper view

Expose focused helpers over the closed XML tree rather than a second document
model. The exact helper surface is:

```jet
decode<T: Codable>(text: String,
                   options: XMLParseOptions{XMLParseOptions.safe()})
    -> T [FieldError]!
decode_bytes<T: Codable>(bytes: [U8],
                         options: XMLParseOptions{XMLParseOptions.safe()})
    -> T [FieldError]!
root(document: Dyn) -> Dyn XMLError!
expanded_name(node: Dyn)
    -> {raw: String, prefix: String?, local: String, namespace_uri: String?} XMLError!
attribute(element: Dyn, name: String) -> String? XMLError!
content(element: Dyn) -> [Dyn] XMLError!
```

Select attributes by local name or Clark name, never by prefix. `attribute`
returns `normalized_value`; a found attribute with an unresolved entity returns
`XMLError` kind `Entity`. `content` returns exact child nodes in source order.
Keep `XMLError` and source locations in these helpers. Typed decode projects
parse, projection, and Codable shape failures into one `[FieldError]` list;
the root path is empty and nested paths use the same field/index segments as
every other codec. Do not add another query or wrapper type. (D-ENCXML-PROJECTION1=A)

```jet
use xml: core.encoding.xml

#Codable
Catalog: struct { book: [Book] }
#Codable
Book: struct {
    #Rename("@id") id: String,
    title: String
}

run: fn() (XMLError | [FieldError])! {
    source: "<catalog><book id=\"7\"><title>Hi</title></book></catalog>"
    document: xml.parse(source) !! return
    root: xml.root(document) !! return
    name: xml.expanded_name(root) !! return
    print(name.local)
    print(xml.attribute(root, "id")! ?? "missing")
    children: xml.content(root) !! return
    loop child in children {
        child_name: xml.expanded_name(child) !! return
        print(child_name.local)
    }
    catalog: xml.decode<Catalog>(source) !! return
    wire: xml.to_bytes(document, xml.XMLRenderOptions.safe()) !! return
    decoded: xml.decode_bytes<Catalog>(wire) !! return
    print(catalog.book.len())
    print(decoded.book[0].title)
}
```

The node sequence remains ordered and lossless, including document type,
comments, CDATA, and entity references:

```jet
use xml: core.encoding.xml

inspect: fn() (XMLError | [FieldError])! {
    source: "<!DOCTYPE p [<!ENTITY legal 'ok'>]><p a='1'>hi <b>x</b><!--c--><![CDATA[<&]]>&legal;</p>"
    document: xml.parse(source) !! return
    root: xml.root(document) !! return
    name: xml.expanded_name(root) !! return
    print(name.local)
    print((xml.attribute(root, "a") !! None) ?? "missing")
    children: xml.content(root) !! return
    print(children.len())
}
```

The child order in `children` is `text`, `element`, `comment`, `cdata`,
`entity_ref`; the first two printed values are `p` and `1`, and the child
count is `5`.


## JSON numbers and canonical output

Keep one JSON number tokenizer for dynamic and typed decoding. Untyped
`json.parse` keeps each valid number token as `Dyn.Number`, preserving its
exact spelling: `1.50` re-renders as `1.50`, and `1e400` and integers beyond
any machine width parse exactly. Typed `json.decode<T>` and `data.json<T>`, and
a typed read of a parsed `Dyn.Number`, consume that token at the destination,
which checks range there. `Decimal` parses the token directly,
preserving sign, exponent, and lexical scale (`12.340` remains `12.340`).
The exact integer destination is arbitrary-precision `Int` under D-INTBIG1 and
D-TYPE2-NUM1; `JetBigInt` is internal storage, not a user-facing decode
target. Exact `Int` rejects non-integral fractions. `Float` rejects a token
outside binary64's finite range, so `json.decode<Float>("1e9999")` is an
error. Neither target falls back to quoted text or round-trips through
binary64.

Whole-value and stream decoding share the tokenizer, projection, limits, and
field-error vocabulary. Invalid JSON, `NaN` and `Infinity` spellings, target
mismatch, non-finite `Float` reads, fixed-width overflow, and
digit/exponent-limit failures remain ordinary JSON or `[FieldError]` values.
Canonical output uses the separate JSON canonicalization law; this decision
adds no second writer. (D-DATATREE-RULES1=A; D-INTBIG1; D-TYPE2-NUM1)

Use RFC 8785 JSON Canonicalization Scheme for hashing and signing. It must not
depend on incidental renderer behavior: `json.canonical` is the JCS contract,
while `json.to_string` and `json.to_string_pretty` remain ordinary renderers
and are not hashing contracts. Canonicalization is recursive, emits UTF-8
without BOM or trailing LF, emits no insignificant whitespace, preserves array
order, rejects duplicate object keys, never normalizes Unicode, never coerces
Bytes, numbers, or text, and never emits NaN or infinity.

A canonicalization failure is `encoding.EncodingError` with format JSON, no
cause, byte offset 0, no line or column, the exact `Dyn` path, and the
option's kind and reason. The public operation is

```jet
canonical(data: encoding.Dyn,
          limits: encoding.EncodingLimits = encoding.EncodingLimits.safe())
    -> String encoding.EncodingError!
```

Validate `EncodingLimits` in field order before traversal. Retain
`buffer_bytes` and expansion fields in the shared type but do not consume
them. `max_depth` bounds `Dyn` container nesting with root-container
depth 1; `max_total_bytes`, when `Val(n)`, bounds final UTF-8 output bytes;
`max_item_bytes` bounds aggregate live canonical-object workspace. Render
arrays directly into one final output allocation and buffer object members for
sorting. Excluding caller-owned `Dyn` and the returned `String` after
transfer, codec-owned live heap is at most
`current_output_bytes + max_item_bytes + (256 * max_depth) + 65536` bytes.
Return `Limit` before retaining crossing output or workspace bytes. The
aggregate workspace is the sum of encoded keys, UTF-16 comparison keys,
separators, and not-yet-emitted canonical child bytes across all simultaneously
open nested objects; bound the aggregate, not each object independently. The
reader/writer path buffers through `ObjectEnd`, rejects duplicate keys or an
invalid value before accepting/emitting that buffered object, and follows the
same terminal and allocator law. Whole-value and reader/writer bytes are
identical for one event tree.

Under the shared streaming surface, `json.writer(..., canonical: true)` uses
the identical serializer, key comparator, domain checks, errors, and output
bytes. (D-JSONCANON1=A)

The input must be I-JSON. Bool and Null use their ordinary spellings. Text is
preserved scalar-for-scalar: U+0008, U+0009, U+000A, U+000C, and U+000D use
`\\b`, `\\t`, `\\n`, `\\f`, and `\\r`; other U+0000..U+001F use lowercase
`\\u00xx`; quote and reverse solidus are escaped; every other scalar emits
unchanged; slash never escapes. Reject invalid Unicode. Ordinary Jet `String`
cannot construct a lone surrogate.

Sort object keys recursively by unsigned UTF-16 code units of the raw,
unescaped key, with the prefix-shorter key first. Use the RFC 8785 frozen
ECMAScript `Number::toString` / ECMA-262 7.1.12.1 Note-2 shortest-
round-tripping binary64 algorithm, verified against RFC 8785 Appendix B.
`Float -0.0` emits `0`; finite `Float` uses that algorithm; NaN and either
infinity reject `Unsupported` with reason
`JCS cannot encode a non-finite Float`. Admit a `Dyn.Int` only when
IEEE-754 roundTiesToEven conversion to binary64 represents the same
mathematical integer: `9007199254740992` is admitted, while `9007199254740993`
is not. Serialize an admitted integer with the same ECMAScript algorithm.
Reject a non-representable integer with `Unsupported` and reason
`JCS requires Int exactly representable as IEEE 754 binary64; encode this integer as Text`.
Reject Bytes with `Unsupported` and reason
`JSON cannot encode Bytes; encode bytes as Text explicitly`. Reject duplicate
keys with `Syntax` and reason `JCS requires unique object keys`. Do not use a
locale, host formatter, Unicode normalization, decimal pre-rounding, or
external crate. (D-JSONCANON1=A; I8)

The breaking return and byte correction use edition `2027`; edition `2026`
keeps its compatibility signature and prototype bytes. `jet fix` is the
migration authority: it rewrites the canonical call and fallible handling,
reports affected hashing/signing fixtures, and leaves an explicit limits
argument only where the source already carried one. The beginner path is one
`json.canonical(data)` call for ordinary interoperable `Dyn`; the expert
path makes input domain, UTF-16 order, number algorithm, errors, buffering,
bytes, and edition transition auditable. Both whole-value and reader/writer
paths invoke one semantic writer. Independent evidence covers RFC 8785
vectors, number and key-order boundaries, invalid values, limits, chunk
boundaries, cross-tier byte parity, terminal errors, and edition migration.
Compiler and runtime code remain std-only; new compiler diagnostics remain
I4-gated, while runtime `EncodingError` text follows the shared law.

```jet
use json: core.encoding.json

run: fn() {
    data: json.parse(`{"b":-0.0,"a":1e30}`) !! panic("parse")
    canonical: json.canonical(data) !! panic("canonical")

    print(canonical)
}

// {"a":1e+30,"b":0}
// json.canonical(json.parse("9007199254740993"))
// JSON Unsupported at byte 0, path $: JCS requires Int exactly representable as IEEE 754 binary64; encode this integer as Text
```

## JSON with comments

`core.encoding.jsonc` is the one commented JSON dialect. It reads `//` line
comments and `/* */` block comments outside strings as whitespace and is
otherwise strict JSON: a trailing comma, a repeated object key, a `NaN` or
`Infinity` spelling, invalid UTF-8 and every `EncodingLimits` bound stay
errors, numbers keep their exact token, and `max_total_bytes` counts comment
bytes. It shares the JSON parser: each comment byte becomes a space and a line
break inside a block comment stays, so an error's byte offset, line, column
and path are those of the text as written. A block comment that never closes
is `Truncated` at its `/*`. Errors carry format JSON.

Strict `core.encoding.json` still rejects a comment, at the comment's first
byte, with a reason naming `core.encoding.jsonc`. The dialect exports `parse`,
`parse_allow_duplicates`, `decode<T>` (a parse failure is one root
`FieldError` naming its line and column) and `to_string`, which writes ordinary
JSON; comments are not preserved. (D-CORE-JSONC1=A)

```jet
use jsonc: core.encoding.jsonc

#Codable
CountRecord: struct {
    count: Int,
}

run: fn() {
    record: jsonc.decode<CountRecord>("{{\n// count setting\n\"count\":2\n}}") !! panic("decode")
    print(record.count)
}

// 2
// jsonc.parse("[1, // last\n]") is Err: trailing commas are not allowed in JSON (line 2, column 1)
```

## INI configuration

`core.encoding.ini` is the one INI dialect. `parse` reads a document into a
`Dyn` Object of section Objects whose values are Text, in source order and
spelled as written; it never interpolates or guesses a type. Every option sits
in a named `[section]`, and `key = value` and `key: value` both delimit. `#`
and `;` start a comment only as a line's first non-blank character, so a value
keeps any later `#` or `;`. An indented line continues the option above it,
joined with a line feed; a blank line ends the value, a comment line does not,
and an indented line with no option above it is an error. Names are
case-sensitive. A repeated section or a repeated option in one section is a
Syntax error at the repeat that names the line of the first; an option before
the first header, an option without a delimiter and a malformed header are
Syntax errors at their line and column, with path `/section/key` where one
applies. `max_total_bytes` bounds the text and `max_item_bytes` each joined
value. Errors carry format INI.

`decode<T>` reads the same text into a `Codable` type. `DEFAULT` stays an
ordinary section of the `parse` tree; a typed decode gives every other section
the `DEFAULT` options it does not set itself and does not read `DEFAULT` as a
section of its own. A value converts by its field's declared type: an Int is
an exact signed decimal, a Float a finite decimal, a Bool one of `1`, `yes`,
`true`, `on`, `0`, `no`, `false` or `off` in any case, and a String stays
text; each refusal is its own `FieldError` at `section.key`, and a parse
failure is one root `FieldError` naming its line and column. Interpolation is
opt-in: `decode_interpolated` expands `%(key)s` and `%%`, and
`decode_interpolated_extended` expands `${key}`, `${section:key}` and `$$`.
Both expand every option eagerly and fail at `section.key` on a missing
reference, a cycle, malformed syntax, a reference nested deeper than
`IniLimits.max_interpolation_depth` (32) or output beyond
`max_interpolated_bytes` (8 MiB). `to_string` writes an Object of section
Objects with Text, Bool or number values deterministically, one `key = value`
line per option, continuation lines indented by four spaces and a blank line
between sections; any value, name or shape `parse` would not read back the
same is `Unsupported` at its path, and comments are not preserved. Nothing
reads the environment or discovers files. (D-CORE-INI1=A)

```jet
use ini: core.encoding.ini

#Codable
Server: struct {
    port: U16,
    debug: Bool,
}

#Codable
Config: struct {
    server: Server,
}

run: fn() {
    config: ini.decode<Config>("[DEFAULT]\ndebug = no\n[server]\nport = 8080\n") !! panic("decode")
    print("{config.server.port} {config.server.debug}")
}

// 8080 false
// ini.parse("[a]\nx = 1\nx = 2\n") is Err: duplicate option `x` in section `a` (first at line 2) (line 3, column 1)
```

## Layered JSON configuration

`core.args.layers` loads one configuration from layered JSON files.
`load_json_layers<T>(paths, root, include_key, limits)` reads each file of
`paths` in the order given; every one must lie below `root`. An object member
named `include_key` holds one path or a list of paths, each relative to the
file that names it. The member is applied where it stands, so a later member
of the same object overrides what the include set, and a later file overrides
an earlier one. Objects merge member by member and the last value wins; an
array or scalar replaces what was there. An object inside an array resolves
its own includes. The merged tree is decoded into `T` once, at the end,
through the ordinary `Decode` path.

Files are opened through the root directory one component at a time without
following links. An absolute include, a path that climbs out of the root and
a `paths` entry outside it are `Escape`. A symbolic link anywhere on the way
to a file is `Link`. A file that includes itself through any chain, judged by
file identity, is `Cycle`. The same file named twice side by side is no cycle:
it is read once and applied at each place. `ConfigLimits` bounds the number
of files opened (`max_files`, 64), the include nesting (`max_include_depth`,
32), the bytes read across all files (`max_total_source_bytes`, 64 MiB) and
each file's parse (`encoding`, the strict JSON `EncodingLimits`); a breach is
`Limit`.

Every refusal is one `ConfigError` with its `failure` kind and the include
chain from a `paths` entry to the file at fault, each written relative to the
root. An unreadable file is `IO` and carries its `IOError`, so a missing file
is `NotFound`. A parse failure is `Encoding` and carries its `EncodingError`.
An include member that is not a path or a list of paths and a file that
holds no object are `Include`. When `T` refuses the merged tree, the error
is `Fields`, and each `ConfigField` pairs the `FieldError` with the chain of
the file that last set that field or its nearest parent. A reason is cut
before any quoted value, so no configured value, secrets included, reaches
the error. Nothing reads the environment or searches for files.
(D-CORE-CONFIG-LAYERS1=A, D-CORE-LAYERS1=A)

```jet
use {
    file_path: core.files.path
    layers: core.args.layers
    core.files.path.[Path]
}

#Codable
Settings: struct {
    name: String,
    workers: Int,
}

run: fn() {
    // base.json: {"name": "base", "workers": 1}
    // app.json:  {"include": "base.json", "workers": 8}
    settings: layers.load_json_layers<Settings>([Path]{file_path.of("config/app.json")}, file_path.of("config"), "include") !! panic("{err:Debug}")
    print("{settings.name} {settings.workers}")
}

// base 8
// with "workers": "hunter2" in app.json the error is
// Fields: workers from app.json: expected Int
```

## CBOR binary interchange

Use CBOR (RFC 8949) as the canonical binary interchange format. An IETF
standard with a deterministic profile gives stable bytes for hashing, signing,
and content-addressed stores, while native binary strings and a clean
extension model outweigh MessagePack's ecosystem edge; one format preserves
I8. The whole-value verbs are `parse`, typed `decode<T>`, `to_bytes`, and
`to_bytes_canonical`; CBOR has no `to_string`. (D-ENCBIN1=A)
```jet
use {
    crypto: core.crypto
    cbor: core.encoding.cbor
}

#Codable
Tick: struct { count: Int }

run: fn() {
    tick: Tick{ count: 1 }
    bytes: cbor.to_bytes(tick) !! panic("encode")
    back: cbor.decode<Tick>(bytes) !! panic("decode")
    hash: crypto.sha256(cbor.to_bytes_canonical(tick) !! panic("canonical"))
    _: back
    print(hash)
}
```


The exact namespace is `core.encoding.cbor`. It exports `CBOROptions`,
`CBORError`, `CBORErrorKind`, `parse`, `decode`, `to_bytes`, and
`to_bytes_canonical`; shared `Dyn` remains `core.encoding.Dyn`.
Use these current-signature forms:

```jet
parse(bytes: [U8],
      options: cbor.CBOROptions{cbor.CBOROptions.safe()})
    -> encoding.Dyn cbor.CBORError!
decode<T: Codable>(bytes: [U8],
                   options: cbor.CBOROptions{cbor.CBOROptions.safe()})
    -> T [FieldError]!
to_bytes<T: Codable>(value: T) -> [U8] cbor.CBORError!
to_bytes_canonical<T: Codable>(value: T) -> [U8] cbor.CBORError!
```

`parse` decodes one complete item to `Dyn`. Typed `decode<T>` uses the
same checked CBOR event/value engine directly into `T`. `to_bytes` emits
preferred interoperable CBOR; `to_bytes_canonical` selects RFC 8949 section
4.2.1 Core Deterministic Encoding in that encoder. Do not add a canonical-mode
enum or flag: one hash/signature spelling has one byte law. `Dyn`
satisfies `Codable`, so both byte verbs accept it without another overload or
encoder. There is no CBOR `to_string`; binary `parse` and `to_bytes` are the
analogs of text `parse` and `to_string`. (D-ENC-CBOR-SURFACE1=A; I8)

Map Codable `[U8]` to CBOR major type 2 and decode it back; never degrade it to
an integer array. Other Codable lists use major type 4, structs/maps use major
type 5 with text keys, strings use major type 3, and scalar mappings follow
Jet types. `parse` into `Dyn` maps a major-type-2 byte string to `Dyn.Bytes`,
tag 0 (RFC 3339 text) to `Dyn.DateTime` with the written offset, and tag 1
(epoch seconds, Int or Float) to `Dyn.DateTime` at offset `+00:00`; encoding
writes `Dyn.Bytes` as major type 2 and `Dyn.DateTime` as tag 0 with its
canonical RFC 3339 text, in both preferred and canonical form (D-INFER-PRIVATE1=A).
`Bytes` is a public `Dyn` variant: ordinary `.Bytes(bytes)` patterns bind its
`[U8]` payload without an audited unsafe region or a Core-only source origin.
Reject every other tag, bignums outside `Int`, non-text map keys, duplicate text
keys, undefined/unsupported simple values, and all values outside `Dyn`; never
coerce. Typed `decode<T>` accepts only shapes admitted by `T`'s one Codable
schema. (D-ENC-DYN1; D-ENC-CBOR-SURFACE1=A)

`CBOROptions` is exactly
`{max_depth:Int,max_items:Int,max_bytes:Int,require_canonical:Bool}`.
`safe()` is
`{max_depth:256,max_items:1000000,max_bytes:1073741824,
require_canonical:false}`. Legal ranges are `1..4096`, `1..1000000000`, and
`0..1073741824` for the first three fields. Validate in field order before
reading input. `require_canonical: false` accepts every otherwise-supported
RFC 8949 encoding, including valid section 4.2.3 length-first map order as
ordinary noncanonical input; `true` requires section 4.2.1 Core form.

A root scalar has depth 0; a root array, map, or indefinite string has depth
1; entering each nested array, map, or indefinite string adds one.
`max_items` counts each encoded data item exactly once: scalar and container
items, map keys under the same scalar/container rule, map values, and each
definite chunk inside an indefinite text or byte string. A map key has no
additional surcharge and break bytes add zero. Count a tag before rejecting
it.

`max_bytes` first bounds input length and then independently bounds peak live
requested allocation. Count actual requested capacities before allocator
calls: byte/text payload capacity in bytes; array capacity times
`size_of(Dyn)`; map capacity times `size_of((String,Dyn))` plus key
capacities; decode-stack capacity times frame size; and error/path `String`
capacities. A reallocation prospectively replaces its old capacity charge with
the new one; freeing subtracts it. Exclude input-slice storage and allocator
metadata. Use arbitrary-precision arithmetic for every counter and capacity
product; return `Limit` before allocation or retention on a crossing, so
integer overflow cannot wrap. Tests pin logical accounting and a
counting-allocator ceiling of `max_bytes` plus allocator metadata for the exact
allocation sequence.

`CBORError` is exactly
`{kind:cbor.CBORErrorKind,byte_offset:Int,path:String,reason:String}`.
`CBORErrorKind` is the closed enum `Syntax`, `Truncated`, `Unsupported`,
`Limit`, `TypeMismatch`, `TrailingData`, and `NonCanonical`. `byte_offset` is
the zero-based byte beginning the failing item, or input length when required
bytes are missing; encoder/type errors use 0. The path root is `$`; an array
index appends `[<unsigned-decimal>]` with no leading zero except 0, and a text
map key appends `[<JSON-string>]`, including quotes and JSON escapes with
lowercase `\u00xx`. Examples are `$[0]`, `$["payload"]`, `$["a.b"]`, and
`$["x\"y"]`; no bare `.key` form exists. Before a key decodes, the map path
is its container prefix; otherwise use the deepest known prefix. The reason
names the rejected major/additional value, target expectation, limit, or
canonical rule. `parse` and `decode` reject trailing bytes with
`TrailingData`. Do not return a partial tree or typed escape; runtime failures
are Core values, not compiler diagnostics. Wrong static argument or target
types reuse existing Core diagnostics; a new compiler diagnostic requires
Diagnostics registration and I4 tests/UI.

Default `to_bytes` is deterministic for one Jet value within one toolchain but
promises only valid preferred-CBOR interoperability, not cross-version hash
identity: structs follow Codable field order and `Dyn` objects preserve
semantic order. Emit definite lengths, shortest integer and length arguments,
UTF-8 text, direct byte strings, and preferred Float representation; never
emit tags or indefinite containers. `to_bytes_canonical` is the one
hash/signature mechanism. It emits definite lengths, shortest integer and
length arguments, preferred shortest Float width preserving the Jet value,
canonical NaN `0xf97e00`, preserved signed zero, and rejects duplicate encoded
keys. RFC 8949 section 4.2.1 Core ordering sorts keys by pure unsigned
bytewise order.

When `require_canonical` is true, validate original bytes rather than a
re-encoded approximation. Reject length-first-only ordering, indefinite
lengths, non-shortest arguments, non-preferred floats or NaNs, duplicate keys,
and every other Core-profile violation with `NonCanonical` at the first
offending item. Normal parsing accepts noncanonical but valid supported
encodings and returns the same semantic value. Neither mode accepts a value
outside the `Dyn`/Codable laws.

Edition `2026` retains legacy `encode` and Dyn-returning `decode`. Edition
`2027` exposes canonical `to_bytes` and `parse` names and shared typed errors;
edition `2028` removes deprecated entries. `jet fix` plus an explicit edition
upgrade is the migration authority. There is no permanent alias,
return-type-only overload, or second canonical encoder.

CBOR reader/writer handles use the codec-native pull contract, the same
`DataEvent`/Codable engine, field-by-field `CBORError` projection into shared
`EncodingError`, and the same deterministic writer mode. Reader/writer mode
cannot bypass the Dyn, limits, error, or canonical laws. Only
`json.writer` has a `canonical:` constructor argument; CBOR canonical bytes
use `to_bytes_canonical`. The beginner path is `to_bytes(value)` and typed
`decode(bytes)`; the expert path exposes tree values, exact errors/offsets/
paths, bounded decoding, canonical validation, native bytes, and RFC output.
All paths share one engine and Codable mapping. (D-ENC-CBOR-SURFACE1=A;
D-ENCSTREAM-SURFACE1=A)

Project whole-value CBOR errors into the shared stream error law:
`CBORError` `Syntax` maps to `EncodingErrorKind.Syntax`, `Truncated` to
`Truncated`, `Unsupported` to `Unsupported`, and `Limit` to `Limit`.
`TypeMismatch`, `TrailingData`, and `NonCanonical` map to `Syntax`. Copy
format, `byte_offset`, path, and reason; line and column remain `None`, and
cause remains `None`. Underlying file I/O bypasses `CBORError` and maps
directly to `EncodingErrorKind.IO` with its handle-free `EncodingCause`. No
`CBORErrorKind` maps to `State`; reserve `State` for writer lifecycle/order
misuse. Terminal clone/equality follows the shared reader/writer law.
(D-ENC-CBOR-SURFACE1=A; D-ENCSTREAM-SURFACE1=A)


```jet
use cbor: core.encoding.cbor

#Codable
Packet: struct { id: Int, payload: [U8] }
#Codable
Header: struct { id: Int }

run: fn() {
    packet: Packet{ id: 7, payload: [U8]{222, 173} }
    bytes: cbor.to_bytes(packet) !! panic("encode")
    decoded: cbor.decode<Packet>(bytes) !! panic("decode")
    stable: cbor.to_bytes_canonical(packet) !! panic("canonical")
    data: cbor.parse(cbor.to_bytes(Header{ id: 7 }) !! panic("header"), cbor.CBOROptions.safe()) !! panic("parse")
    _: decoded
    _: stable
    _: data

    malformed: [U8]{0xA2, 0x62, 0x69, 0x64, 0x07, 0x67, 0x70, 0x61, 0x79, 0x6C, 0x6F, 0x61, 0x64, 0x42, 0xDE}
    failed: cbor.decode<Packet>(malformed) !! panic("expected failure")
    _: failed
}

// Err([FieldError{ path: "[\"payload\"]", reason: "CBOR Truncated at byte 15: CBOR byte string declares 2 bytes but input ended after 1" }])
```

## BSON documents

`core.encoding.bson` is one strict BSON 1.1 profile. `parse` reads exactly
one document into a `Dyn` Object, `decode<T>` reads it into a `Codable` type
and `encode` writes a value's document; streaming BSON is not part of this
surface. Every declared length (document, string, binary, scoped code) is
checked against the bytes that remain before anything is kept, every
document and string ends with its NUL, and short input and trailing bytes are
errors. A repeated key in one document, an array whose keys are not `0`, `1`,
... in order, a Bool byte other than 0 or 1, invalid UTF-8, an unknown
element type, a reserved binary subtype (10 to 127), a subtype payload of the
wrong shape (UUID, MD5 and encrypted are 16 bytes; subtype 2 repeats its
length; a vector names int8, float32 or packed bit and keeps its padding bits
zero) and regex options not drawn from `ilmsux` in alphabetical order are
errors at the element's byte and path (`$.key`, `$[i]`).

The `Dyn` categories are the shared ones: double is Float, string Text,
document Object, array Array, bool Bool, null Null, int32 and int64 Int,
binary subtype 0 Bytes and a UTC datetime `Dyn.DateTime` at `+00:00`.
ObjectId, the other binary subtypes, timestamp, regex, JavaScript, scoped
JavaScript and decimal128 have no `Dyn` category: `parse` reports them as
`Unsupported`, and `decode<T>` and `encode` carry them through the module's
public records `Binary`, `ObjectID`, `Timestamp`, `Regex`, `JavaScript`,
`JavaScriptScope<T>` and `Decimal128` (a bare `Regex` stays `core.regex`'s, so
this one is spelled `bson.Regex`). JavaScript stays inert text. Undefined, DBPointer and Symbol
(deprecated) and MinKey and MaxKey (database sort sentinels) are bounds-checked
and then `Unsupported`.

The writer needs an Object at the root, picks int32 when an Int fits and int64
otherwise, and reports an Int beyond int64, a datetime off UTC or below a
whole millisecond, a key or regex part holding a NUL, a repeated key and a
malformed typed value as `Unsupported` at its path. `EncodingLimits` bounds the
input (`max_total_bytes`), nesting (`max_depth`), each key, string and binary
payload (`max_item_bytes`) and the output. Errors carry format BSON.
(D-CORE-BSON1=A; D-CORE-BSON-ADOPT1=A; D-CORE-BSON-PROFILE1=A)

```jet
use {
    core.encoding.bson.[ObjectID]
    bson: core.encoding.bson
}

#Codable
Stored: struct {
    id: ObjectID,
    count: Int,
}

run: fn() {
    bytes: bson.encode(Stored{id: ObjectID{bytes: [U8]{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}}, count: 2}) !! panic("encode")
    back: bson.decode<Stored>(bytes) !! panic("decode")
    print("{bytes.len()} {back.count}")
}

// 32 2
// bson.parse(bytes) is Err: Unsupported at $.id, an ObjectID has no Dyn category
```

## MessagePack values

`core.encoding.msgpack` is one strict MessagePack 2.0 profile. `parse` reads
exactly one value into a `Dyn` tree, `decode<T>` reads it into a `Codable`
type and `encode` writes a value; streaming MessagePack is not part of this
surface. The root is any value. Short input is `Truncated`, and bytes after
the value are a `Syntax` error. Every length is checked against the bytes
that remain before anything is kept. So is every count: an array of n values
needs at least n bytes and a map of n entries at least 2n.

The rest of the profile:
- **Integers:** every int and uint wire form reads as an exact `Int`, out to
  uint64 and int64, and never passes through a float. A typed target checks
  its own bounds.
- **Floats:** float32 widens exactly to `Float` and float64 is `Float`. A
  nonfinite float is `Unsupported`.
- **Other categories:** str is strict UTF-8 Text, bin is `Dyn.Bytes` (a `[U8]`
  writes bin), nil is Null, array is Array and map is Object.
- **Map keys:** a key is a string. A key of any other type is `Unsupported`,
  never turned into text, because a Jet map decodes by String key. A repeated
  key is an error.
- **Timestamps:** extension type -1 is the standard timestamp. Its 32-, 64- and
  96-bit forms (in any extension container of 4, 8 or 12 bytes) read as
  `Dyn.DateTime` at `+00:00`, with the nanoseconds checked to at most
  999999999 and the seconds exact. A timestamp no Jet DateTime holds is
  `Unsupported` rather than truncated.
- **Other extensions:** every other extension type keeps its signed type and
  payload through the module's one public record, `Extension{type: I8, bytes:
  [U8]}`. `parse` has no `Dyn` category for it and reports `Unsupported`;
  `decode<T>` and `encode` carry it. An `Extension` target also accepts a
  timestamp, as its type -1 payload.
- **0xC1:** the byte 0xC1 is never used and is a `Syntax` error.
- **Unknown fields:** they follow the target's `Codable` policy: ignored by
  default, refused under `unknown: .Deny`. In `decode<T>` an unknown field
  holding an extension is still a value, so a `Dyn` field keeps it.

The writer picks the smallest integer form, float64 for every Float, the
smallest str, bin, array, map and extension header, and the smallest
timestamp form (32-bit seconds, then 34-bit seconds with nanoseconds, then
int64 seconds). It reports these as `Unsupported` at their path:
- an Int beyond uint64 or int64;
- a nonfinite Float;
- a `Number`;
- a DateTime off UTC;
- an `Extension` of type -1 whose payload is not a timestamp;
- a malformed carrier;
- a repeated key.

Alternate legal encodings read the same, and the writer does not promise to
reproduce the input's widths. `EncodingLimits` bounds the input
(`max_total_bytes`), nesting (`max_depth`), each string, binary and extension
payload (`max_item_bytes`) and the output. Errors carry format MSGPACK. The
codec is ordinary Jet over `Dyn` and `Codable`, with no separate runtime.
(D-CORE-MSGPACK1=A; D-CORE-MSGPACK-PROFILE1=A)

```jet
use {
    core.encoding.msgpack.[Extension]
    msgpack: core.encoding.msgpack
}

#Codable
Tagged: struct {
    count: Int,
    tag: Extension,
}

run: fn() {
    bytes: msgpack.encode(Tagged{count: 2, tag: Extension{type: I8{1}, bytes: [U8]{2}}}) !! panic("encode")
    back: msgpack.decode<Tagged>(bytes) !! panic("decode")
    print("{bytes.len()} {back.count} {back.tag.type}")
}

// 15 2 1
// msgpack.parse(bytes) is Err: Unsupported at $.tag, extension type 1 has no Dyn category
```

## BEVE values

`core.encoding.beve` is one strict BEVE Version 2 profile. `parse` reads
exactly one value into a `Dyn` tree, `decode<T>` reads it into a `Codable`
type and `encode` writes a value. Streaming, header inspection and
caller-buffer forms are not part of this surface. The wire is
little-endian. Every value opens with a header byte whose low three bits
are its type. SIZE is a compressed count: the low two bits of its first
byte select a 1-, 2-, 4- or 8-byte field, which holds the count shifted
left by two, so the counts 63, 16383 and 2^30 - 1 are the last ones each
field holds. A reader takes a count in a wider field than it needs.

The rest of the profile:
- **Whole input:** the input is one complete value. Short input is
  `Truncated`, and bytes after the value are a `Syntax` error. Every SIZE is
  checked against the bytes that remain before anything is kept. A typed
  array's SIZE is first multiplied by its element width, so a 62-bit count
  never allocates.
- **Reserved bits:** a header bit the specification leaves unspecified must
  be zero. Type 7, number kind 3, object key kind 3, typed-array subtypes
  past aligned and extension IDs past 3 are reserved. Each is a `Syntax`
  error. So are nonzero padding bits after the last Bool of a packed Bool
  array, whose bits are packed least significant first.
- **Numbers:** int8 to int128 and uint8 to uint128 read as an exact `Int`.
  float32 and float64 read as `Float`. bfloat16, float16, float128,
  integers wider than 128 bits and nonfinite floats are `Unsupported`. A
  typed target checks its own bounds.
- **Strings and objects:** a string, an object key and a string-array
  element are strict UTF-8. An object needs string keys: an integer-keyed
  object is `Unsupported`, never turned into text. A repeated key is an
  error.
- **Arrays:** typed arrays of numbers, Bools and strings read as an Array of
  their values at their declared widths. A generic array is an Array.
- **Outside the profile:** an aligned typed array and every extension (data
  delimiter, matrix, complex) are `Unsupported`. So is the Version 1 type tag
  (extension 1). A Version 2 read never takes it, or any other Version 1
  form, in place of a value.

The writer emits Version 2 only:
- null and Bool;
- an Int as the narrowest of int32, int64, uint64, int128 and uint128 that
  holds it (int32 is the narrowest, so the count fixture writes byte for
  byte);
- a Float as float64;
- Text as a string;
- Bytes as a uint8 typed array (which reads back as an Array of Int, as a
  `[U8]` target accepts);
- Arrays as generic arrays and Objects with string keys.

Each SIZE takes its smallest field. A `Number`, a `DateTime`, a nonfinite
Float, an Int beyond 128 bits and a repeated key are `Unsupported` at their
path. `EncodingLimits` bounds the input (`max_total_bytes`), nesting
(`max_depth`), each string and typed-array payload (`max_item_bytes`) and
the output. Errors carry format BEVE. The codec is ordinary Jet over `Dyn`
and `Codable`. (D-CORE-BEVE1=A)

```jet
use {
    core.encoding.[bytes_to_hex]
    beve: core.encoding.beve
}

#Codable
CountRecord: struct {
    count: I32,
}

run: fn() {
    bytes: beve.encode(CountRecord{count: I32{2}}) !! panic("encode")
    back: beve.decode<CountRecord>(bytes) !! panic("decode")
    print("{bytes_to_hex(bytes)} {back.count}")
}

// 030414636f756e744902000000 2
```

## Property lists

`core.encoding.plist` is one strict property-list profile over both forms.
`parse` reads the bytes of either form into a `Dyn` tree, `parse_string`
reads XML text, `decode<T>` and `decode_string<T>` read into a `Codable`
type, `encode` writes the binary form (`bplist00`) and `to_string` writes
the XML form. Both forms read to the same tree, so a value read from one
writes to the other.

The rest of the profile:
- **Form selection:** byte input is binary only after `bplist00` and XML
  only after `<?xml` or `<plist`, with an optional UTF-8 byte order mark
  first. Anything else is a `Syntax` error. The selected form is validated
  whole, and a failure is never retried as the other form. Other binary
  versions are `Unsupported`.
- **Values:** strings are strict Unicode (ASCII or UTF-16 in binary, whose
  lone surrogates are a `Syntax` error). Integers are an exact `Int` from
  -2^63 to 2^64 - 1; beyond is `Unsupported` on both sides. Reals are a
  finite `Float`. Data is `Dyn.Bytes`, a `[U8]` target. Dictionaries are
  Objects in their order, with string keys; a non-string key is
  `Unsupported` and a repeated key is an error.
- **Dates:** a date is `Dyn.DateTime` at `+00:00`, a `ZonedDateTime`
  target. A binary date is float64 seconds from 2001-01-01T00:00:00Z, read
  to the nearest nanosecond. The writer needs a UTC offset and refuses a
  date that float64 seconds do not hold exactly. An XML date holds whole
  seconds, `YYYY-MM-DDTHH:MM:SSZ`; a date with a fraction is `Unsupported`
  there.
- **UIDs:** a UID (the keyed-archive reference, binary only, 0 to 2^64 - 1)
  keeps its value only through `PlistUID`. `decode<T>` and `encode` carry
  it. `parse` has no `Dyn` category for it and reports `Unsupported`, and
  the XML writer reports `Unsupported`. A UID wider than 8 bytes is
  `Unsupported`.
- **Binary structure:** the trailer's sizes, object count, top object and
  offset table, and every offset and reference, are checked against the
  input before anything is kept. An object that contains itself is a
  `Syntax` error. Objects read again through shared references count
  against `max_expansion_bytes`. Sets, the null marker and fill bytes are
  not values here.
- **XML structure:** only the property-list elements are read, and any
  other element is a `Syntax` error. The document type is never fetched.
  An internal DTD subset, a processing instruction and a declared encoding
  other than UTF-8 are `Unsupported`. Only XML's five entities and character
  references expand, so no reference grows past one character. Comments and
  CDATA are read.

The binary writer lays objects out as plistlib does: each container before
what it holds, a dictionary's keys before its values, the narrowest integer,
count, offset and reference widths, and no shared objects. The XML writer
uses Apple's layout: the standard header, tab indents, base64 data lines of
at most 76 columns less the indent, and `<dict/>` and `<array/>` when empty.
A carriage return in a string is written as `&#13;` so it reads back. A
`Number`, null, a nonfinite Float, a repeated key and a string XML 1.0
cannot carry (for the XML form) are `Unsupported` at their path.
`EncodingLimits` bounds the input (`max_total_bytes`), nesting
(`max_depth`), each string and data payload (`max_item_bytes`),
shared-reference expansion and the output. Both readers hold the whole
input, bounded by `max_total_bytes`; there is no incremental reader.
Errors carry format PLIST. (D-CORE-PLIST1=A)

```jet
use {
    core.encoding.[bytes_to_hex]
    plist: core.encoding.plist
}

#Codable
CountRecord: struct {
    count: Int,
}

run: fn() {
    bytes: plist.encode(CountRecord{count: 2}) !! panic("encode")
    text: plist.to_string(CountRecord{count: 2}) !! panic("to_string")
    back: plist.decode_string<CountRecord>(text) !! panic("decode")
    print("{bytes.len()} {bytes_to_hex(bytes.slice(0, 19))} {back.count}")
}

// 54 62706c6973743030d1010255636f756e741002 2
```

## Erlang External Term Format

`core.encoding.eetf` reads and writes one standalone version-131 term
(D-CORE-EETF1, D-CORE-ETF-CODEC1), not node distribution, `LOCAL_EXT` or a BEAM
runtime. One reader serves the JSON view `to_json(bytes, limits)` and the typed
`decode<T>(bytes, layout, strings, byte_arrays, limits)`; `encode(value, …)`
writes owned bytes. The whole input is one term: trailing bytes are a `Syntax`
error, and a `COMPRESSED` term is accepted only as the whole input, with its
declared size bounded before it is inflated and checked after.

The fixtures: COUNT-ETF-131 `83 74 00000001 6d 00000005 "count" 61 02` and its
atom-keyed form `83 74 00000001 77 05 "count" 61 02` both view as
`{"count":2}` and decode `CountRecord{count: 2}`; `encode(CountRecord{count: 2})`
writes the atom-keyed form.

Atoms, binaries and byte lists stay distinct:

| ETF | JSON view | Typed target |
| --- | --- | --- |
| `true`/`false` atom | boolean | `Bool`, or `Atom` |
| `nil` atom | `"nil"` | an absent optional, or `Atom` |
| other atom | text | `String` (its text) or `Atom` |
| binary | Base64 text | `String` (strict UTF-8) under `strings: .UTF8Binary`; `[U8]` |
| `STRING_EXT`, byte `LIST_EXT` | array of integers | `String` (strict UTF-8 bytes) under `strings: .UTF8ByteList`; `[U8]`; `[Int]` |
| integers, bignums | exact number | `Int` (exact); fixed widths range-checked |
| tuple, proper list | array | a list |
| map | object | a record or `[String: T]` map |

Conversion loss is the documented part of the JSON view: an atom and a UTF-8
binary key read alike, a tuple and a list of the same elements look alike, a
byte list is indistinguishable from a list of small integers, and binaries
become Base64 text. Map keys must be atoms, UTF-8 binaries or proper lists
(Unicode scalars in the view, UTF-8 bytes in typed decode); any other key, and
two keys with the same text, is an error. Pids, ports, references, funs,
exports, `LOCAL_EXT`, atom-cache references, distribution headers, improper
lists, bitstrings that are not byte-aligned and non-finite floats are
`Unsupported`.

Writing is lossy in one direction too: `Dyn` does not separate a record from a
`[String: T]` map, so every object key is written as a UTF-8 atom of at most
255 characters, and an absent optional record field is left out rather than
written as `nil`. Ordinary string values are never atoms; an `Atom` value (an
owned, validated name of at most 255 characters) is the one way to write one.
It travels through `Dyn` as a one-entry object under the private key
`$etf_atom`, which other codecs see as that object. `layout: .Proplist` writes
records and maps as proper lists of `{Key, Value}` 2-tuples and reads a list
whose first element is a 2-tuple as one. `byte_arrays` chooses how `[U8]` is
written (a binary or a byte list); a typed read accepts either. The decision
names the layout enum `Layout`; Core enum names are unique and
`core.compiler.lang.Layout` exists, so the type is `TermLayout`.

Limits are the shared `EncodingLimits`: the input and the output are charged to
`max_total_bytes`, nesting to `max_depth`, and each atom, binary, byte list,
bignum and compressed size to `max_item_bytes`; arities are checked against the
bytes left before anything is allocated.

## Strict base encodings

Use deterministic RFC 4648 encoders: standard base64 emits padding,
base64url emits no padding, and base32 emits uppercase padding. The strict
decoder law is independent of backend behavior. In edition `2027`, strict
base64, base64url, and base32 reject ASCII and non-ASCII whitespace, the other
alphabet, lowercase base32, missing/excess/interior padding, impossible
encoded lengths, and non-zero unused bits. Therefore
`decode(encode(bytes))` succeeds and `encode(decode(text)) == text` for every
accepted strict input. Encoders never wrap lines or gain policy flags.
(D-ENCBASE-STRICT1=A)
The common strict law also governs options A, B, and C's
`decode_canonical` and `decode_url_canonical` functions. The allowance API
below is the A surface; its named arguments are the only transport
deviations.


The strict matrix is:

- Standard base64 accepts `Zg==`, `Zm8=`, `Zm9v`, and empty text; it rejects
  `Zg`, `Zg===`, `Z=g=`, `Zg==\n`, URL `-`/`_`, and `Zh==`.
- Base64url accepts `Zg`, `Zm8`, `Zm9v`, and empty text; it rejects `Zg=`,
  `Zg==`, whitespace, standard `+`/`/`, lengths congruent to one modulo four,
  and `Zh`.
- Base32 accepts `MY======`, `MZXQ====`, `MZXW6===`, `MZXW6YQ=`, `MZXW6YTB`,
  and empty text; it rejects `MY`, `my======`, `MY=======`, `M=Y=====`,
  `MY======\n`, `0`/`1` aliases, and `MZ======`.

RFC 4648 final-quanta rules permit only zero, one, or two trailing `=` in
base64 as required, and only zero, one, three, four, or six in base32 as
required.

The exact edition-2027 APIs are:

```jet
encode: fn(bytes: [U8]) -> String
decode: fn(text: String,
              allow_whitespace: Bool{false},
              allow_missing_padding: Bool{false})
    -> [U8] String!
encode_url: fn(bytes: [U8]) -> String
decode_url: fn(text: String,
                  allow_whitespace: Bool{false},
                  allow_padding: Bool{false})
    -> [U8] String!

encode: fn(bytes: [U8]) -> String
decode: fn(text: String,
              allow_whitespace: Bool{false},
              allow_missing_padding: Bool{false},
              allow_lowercase: Bool{false})
    -> [U8] String!
```

The first group belongs to `core.encoding.base64`; the second group belongs to
`core.encoding.base32`. Return the first failure as
`invalid <base64|base64url|base32> at byte <N>: <reason>`. `N` is the
zero-based byte offset in original UTF-8 input; EOF failures use original input
byte length. Hex digits are uppercase. Exact reasons are `ASCII whitespace is
not allowed`, `byte 0xNN is not in the <standard base64|URL-safe base64|base32>
alphabet`, `padding is not allowed`, `padding may appear only at the end`,
`expected <N> padding characters`, `unexpected padding`, `encoded length
cannot represent whole bytes`, and `non-zero unused bits`.

Examples of the exact contract are:

```text
base64.decode("Zg")
  -> invalid base64 at byte 2: expected 2 padding characters
base64.decode("Zg==\n")
  -> invalid base64 at byte 4: ASCII whitespace is not allowed
base64.decode("Zh==")
  -> invalid base64 at byte 1: non-zero unused bits
base64.decode_url("Zg==")
  -> invalid base64url at byte 2: padding is not allowed
base32.decode("my======")
  -> invalid base32 at byte 0: byte 0x6D is not in the base32 alphabet
base32.decode("MZ======")
  -> invalid base32 at byte 1: non-zero unused bits
```

Named allowances are the only accepted transport deviations. `allow_whitespace`
recognizes only ASCII bytes `0x09`, `0x0A`, `0x0B`, `0x0C`, `0x0D`, and `0x20`
at any position, including before, between, or after padding. Remove them
while retaining an origin-offset map; other Unicode whitespace remains
forbidden. `allow_lowercase` maps base32 `a..z` to `A..Z` after whitespace
removal and accepts mixed case; it never maps `0`/`1` aliases.

For standard base64, `allow_missing_padding` accepts exact RFC padding or no
`=` with cleaned length modulo four equal to 0, 2, or 3; modulo one fails at
original EOF, and partial/interior/excess padding and non-zero unused bits
still fail. Base32 analogously accepts exact padding or no `=` with cleaned
length modulo eight equal to 0, 2, 4, 5, or 7; remainders 1, 3, or 6 fail at
EOF. Base64url is canonically unpadded; `allow_padding` additionally accepts
exact RFC-required zero, one, or two trailing `=` for the data length, never
partial/interior/excess padding.

Apply options in this order: scan original bytes left-to-right, classifying
selected-alphabet bytes, recognized `=` tokens, and allowed whitespace; return
the first disallowed whitespace or byte that is neither in the alphabet nor
`=`; remove allowed whitespace while preserving origins; fold allowed base32
lowercase; validate every recognized `=` in the alphabet-specific padding
phase and report the first offending original `=` offset; validate cleaned
length and padding at original EOF; validate unused bits at the original final
data-symbol offset; decode. Never report `=` as a non-alphabet byte: the
padding phase owns padding-not-allowed, interior, partial, and excess-padding
errors. Options relax only their named forms and never change error precedence
or offsets.

Use one std-only parser and table-driven RFC 4648 vectors across AOT,
`#run`, `jet eval`, REPL, and `jet dev`; parity tests compare every option
combination and malformed corpus case byte-for-byte. Edition `2026` uses one
compatibility parser across those tiers and accepts the historical union with
the same bytes everywhere, never backend drift. A stricter omitted-argument
default is a breaking change in edition `2027`; named strict defaults and
allowances apply there. `jet fix` preserves named allowances while migrating
edition-2026 input and reports data no allowance can preserve. The beginner
path always round-trips encoder output and rejects ambiguous text at the exact
byte; the expert path has narrow named interoperability controls on the same
mechanical decoder, not a second permissive codec. (D-ENCBASE-STRICT1=A)

```jet ignore
use {
    base64: core.encoding.base64
    base32: core.encoding.base32
}

run: fn() {
    body: "Zg=="
    token: "Zg=="
    text: "my======"
    raw: base64.decode("Zg==") !! panic("decode")
    print(raw.len())
    bad: base64.decode("Zg==\n") !! panic("expected failure")
    _: bad
    // Err("invalid base64 at byte 4: ASCII whitespace is not allowed")

    mime: base64.decode(body, allow_whitespace: true) !! panic("mime")
    url: base64.decode_url(token, allow_padding: true) !! panic("url")
    legacy_id: base32.decode(text, allow_lowercase: true, allow_missing_padding: true) !! panic("base32")
    bytes: base32.decode(text, allow_whitespace: true, allow_missing_padding: true, allow_lowercase: true) !! panic("base32")
    _: mime
    _: url
    _: legacy_id
    _: bytes
}

// `jet fix --edition 2027` preserves named relaxations, then audits forms no allowance can preserve.
```

## Byte-to-text and hex

Keep `String.from_bytes` strict: return a typed decode failure at the first
invalid UTF-8 sequence and never substitute text. Keep
`String.from_bytes_lossy` as the explicit lossy spelling; it replaces each
invalid sequence with U+FFFD. Both use one Prelude implementation across
execution tiers.

Keep `core.encoding.hex.decode` strict and exact. Reject surrounding or
internal whitespace, odd-length text, and non-hex characters; do not trim or
silently repair input. These runtime parse/decode failures are typed Core
values, not compiler diagnostics. Executable examples and goldens snapshot
the observable rejection text. (D-BYTESDECODE1=A)

## Caller-owned codec buffers

`core.encoding.base64` (the padded standard alphabet), `core.encoding.base32`
and `core.encoding.hex` each pair their owning conversions with a
caller-owned form that allocates nothing:

```jet ignore
encoded_len: fn(count: Int) -> Int
decoded_len: fn(src: [U8]) -> Int?
encode_to: fn(data: [U8], dst: ^[U8]) -> Int BufferError!
decode_to: fn(src: [U8], dst: ^[U8]) -> Int BufferError!
```

`encoded_len` is the exact length `encode` produces for `count` bytes.
`decoded_len` is the exact byte count `decode` yields, read from the input's
length and trailing `=` alone; it is None for a length no strict text has
(base64 not a multiple of four, base32 not a multiple of eight or a padding
run other than 0, 1, 3, 4 or 6, odd hex). `encode_to` and `decode_to` write
the output over the front of `dst` and return the count written; bytes of
`dst` past the count are untouched. Encoding and decoding are the same
single engine as `encode` and `decode`, so the two forms cannot disagree on
bytes or on the strict decoder's reasons.

The failure is `core.encoding.BufferError{kind, needed, reason}`:

- `.Limit` when `dst` is shorter than the output. `needed` is the exact size
  the output takes and the reason reads `dst holds <N> bytes; the output
  needs <M>`. The size check runs before anything is written, and for
  `decode_to` before any character is read, so a short buffer fails the same
  way whatever characters the input holds; only a length no strict text has
  (`decoded_len` None) is reported as `.Syntax` first.
- `.Syntax` when the strict decoder refuses the input, with `needed` 0 and
  the reason `decode` gives, character for character.

The input of `decode_to` is a borrowed byte view: `src` is a read borrow of
the caller's bytes, read in place and never copied, and `dst` an exclusive
borrow the call writes in place. That view is distinct from the owning
conversions: `decode(text)` and `encode(data)` allocate and return a fresh
`[U8]` or String the caller then owns. Other alphabets (base64url,
base32hex, Ascii85, Base85) keep only their owning forms.

[`Examples/Serde/EncodingFixedBuffers.jet`](../../Examples/Serde/EncodingFixedBuffers.jet)
is the golden: one reused buffer, exact sizes, Limit errors naming the size
they need, and Syntax errors carrying the strict reasons.

## Evidence and migration contracts

Use external encoding corpora under [`Tests/Fixtures/Encoding`](../../Tests/Fixtures/Encoding/)
and their `MANIFEST.tsv` rows for URL, license, and SHA-256 metadata.
[`Tests/Cases/EncodingCorpus/`](../../Tests/Cases/EncodingCorpus/) verifies each
manifest before use. Label local hostile oracles `local`; they are not
independent RFC corpora. Checked examples cover whole-value breadth, base
allowances, reader/writer lifecycle, and shared types; their goldens are under
[`Examples/Data`](../../Examples/Data/).
The matched Python fixture is
[`EncodingJSONStream.py`](../../Examples/Data/JSON/EncodingJSONStream.py).
It uses `json.dump(..., sort_keys=True, separators=(",", ":"))` and
`json.load` for the same canonical file round trip. The parity test must
exercise the Jet fixture on `O0`, `O1`, and `O2`;
E0956 and E0953 are tier failures, not accepted parity results.


Static migration diagnostics `L2001` and `E2002` for `cbor.encode` use
[`Diagnostics.jet`](../../Compiler/Prelude/Diagnostics.jet), the
diagnostic registry, snapshots in
[`Tests/UI/CBOREncodeDeprecated`](../../Tests/UI/CBOREncodeDeprecated/) and
[`Tests/UI/EncodingEdition`](../../Tests/UI/EncodingEdition/), and
[`Tests/Cases/EncodingEdition/`](../../Tests/Cases/EncodingEdition/). Runtime
parse/decode failures remain typed Core values, not compiler diagnostics.

## Encoding provider ownership

The source codec policy calls these existing registered seed leaves directly;
they are not additional public wrappers. Their exact temporary registrations
are journaled in the integration leaf ledger under `JsonStreams7` and die at
native cutover. This inventory distinguishes a source policy receipt from an
unexercised native carrier or runtime receipt.

| Registered provider | Source policy consumer | Provider boundary |
| --- | --- | --- |
| `core.encoding.__edition` | `base32.jet` and `base64.jet` decode entry points | Resolved package edition intrinsic; source selects strict/legacy rules |
| `jet.runtime.encoding.write_bytes` (`priv`) | `stream.jet` JSON push, `csv.jet`, the CBOR and XML writers | Existing file write-all of a borrowed byte window; source owns encoding and limits |
| `jet.runtime.encoding.write_text` (`priv`) | `csv.jet` field output and `stream.jet` JSON push | Borrow UTF-8 storage for existing file write-all |
| `jet.runtime.encoding.flush` (`priv`) | `stream.jet` JSON push, `csv.jet` and the XML writer | Existing file flush; source owns sticky terminal failure |
| `jet.runtime.encoding.utf8_validate` (`priv`) | `CborParse.jet` text chunks, `CborStream.jet`, `csv.jet` queries and `stream.jet` text conversion | Existing strict validator; its Err message is the UTF-8 error text, and source chooses the validation point and maps errors |
| `jet.runtime.encoding.bytes_into_text` (`priv`) | `stream.jet`, `csv.jet`, the CBOR and XML engines and `core.testing` validated text transfer | Borrow exact validated UTF-8 bytes; the String is one copy and the list stays the caller's |
| `jet.runtime.encoding.string_byte` (`priv`) | `stream.jet`, the XML engine and `core.testing` string-byte accessors | Borrow one byte; an index outside the String's bytes is the list-position stop |

The codec readers need no provider: the JSON, JSONL, CSV, XML and CBOR
readers are generic over `R: Reader` and pull bytes through
`Reader.read_into`, so a `FileReader`'s hostile-I/O hooks and OS failures
reach them through `FileReader.read_into`.

Object construction and views, typed-text retention and text-to-bytes
conversion need no provider: `Dyn.Object(entries)` moves the ordered entries
into the Object carrier, `object_entries` borrows them through a checked
`.Object(entries)` pattern bound `from value`, `Dyn.Text` keeps decoded text,
and `String.bytes` copies a text's bytes.

The native Object carrier remains an explicitly gated bridge: these transfers
do not claim that the public `Map` shape has become an ordered source list.
The unused `__object_into_entries` and `__tree_tag` registry rows were removed
along with their seed functions, signatures, gates and native lowering handlers.
A repository-wide reference search found declarations and handlers only, not
any Jet codec, emitter, JS or comptime consumer.

`core.encoding.json.writer` now constructs a source `JSONWriter` around the
existing Jet `stream.JSONPush` policy. `write`, `flush`, and `finish` delegate
within Jet, retaining the event state machine, canonical mode, bounded
allocation checks and sticky errors. File writes and flushes alone cross the
registered provider boundary above. The target remains consumed, default
limits remain safe, and canonical mode defaults to false.

`core.encoding.jsonl.writer` uses the shipped native JSONL policy, not the
earlier source helper's immediate-LF behavior. A successful write emits value
bytes only; the next write closes the preceding LF before validating its new
record. `flush`, `finish` and close write a pending LF. Before emitting a record,
the source preflights decoded tree size/depth and reserves its exact wire size
plus the deferred LF against the total limit. Errors retain native record
index/path projection and sticky-terminal behavior.

Typed `csv.decode<T>` owns the native header-to-record policy in Jet. The
whole-value comma parser retains blank records, doubled quotes, CRLF rules,
Unicode-scalar columns and the exact `E2701` failure text. It intentionally
does not impose streaming `EncodingLimits` on the shipped unbounded whole-value
operation. Each header names a text cell, and a data record must have exactly
the header's cell count: a short or long record is a `row N` error, never
padded or truncated. A header names a field by its exact key; `match: .Words`
reads one written for people (`Unit Price` for `unitPrice`), and two headers
with the same words are then an error. All typed errors are accumulated in data-record order
with the native `row N` path prefix.

One CSV record contract covers the eager `csv.rows`, `csv.dict_rows`, typed
`csv.decode<T>`, the `core.data` CSV loader and the streaming `csv.reader`: a
record ends at LF or CRLF and a bare CR is malformed; a quote may open only an
empty field; an unclosed quote is `Truncated`; errors carry the same reason,
one-based line, scalar column and `$[record][field]` path; `header` drops the
first record; and `skip_blank` drops each record whose fields are all empty.
Ragged records stay physical in `rows` and the reader, and are errors wherever
cells map to a header (`dict_rows`, `decode`, the data loader).

CBOR streams retain the existing `CBORReader`/`CBORWriter` names, consuming
factories, optional pull events and IO method effects. `CBORReader<R>` pulls
from any `Reader`, one byte per read so an IO failure lands at the exact
offset it interrupts.
`Core/Encoding/CBORStream.jet` owns the reader policy (`raw`, `arg`,
`payload`, `string`,
`retain_key`, `close_event`, `next_event`) and writer policy (`scalar`,
`accept`, `write_key`, `close_array`, `close_object`, `write_event`,
`flush_output`, `finish_output`). Definite and indefinite input, chunked
strings, duplicate keys, preferred float widths, retained-item/heap bounds,
error paths and sticky terminal state stay in Jet. Only the already
registered byte write, flush, UTF-8 and allocation leaves remain.
Whole-value float kernels are shared, not reimplemented.

The writer buffers nested encoded items and sorts encoded map keys in
place before committing one definite-length root. `flush` only flushes the
file; it does not close an unfinished container. `finish` requires one
complete root, consumes the writer and preserves the first failure.
Known-answer source tests cover definite/indefinite nesting, chunked text,
all float widths, item/total bounds, map order, and flush/finish behavior.
The checked shared allocation helper distinguishes heap-ceiling failure
from allocator refusal; existing Bool callers still map either to false.

The typed CSV query `core.db.query.query<T>` owns the bounded-input and
validation policy in source.
Its raw read leaf receives the caller's bound, opens once, reports the open
file's metadata size, and reads at most bound+1 bytes (without touching an
already oversized file). Source checks the 512 MiB metadata bound before the
growth bound, validates UTF-8 once, then transfers the allocation without a
copy. CSV syntax and header/SQL-field validation precede typed decode errors;
successful typed rows reuse `rows.query(SQL)`, never a second SQL engine.
The private plain `__QueryRead` carrier keeps the path-based Ambient route,
so the input policy does not introduce an interpreter-only file-handle gap.
