# Design review: mail and MIME parsing in Core

Date: 2026-12-14. Card: Tower 6874 ("Mail and MIME parsing in Core: placement
ballot, then hostile-input parsing"; phase planning, P3, epoch G3).
Reviewed tree: the review worktree at `743ace5c7a0` (clean). Research note under
review: `Docs/Research/2026-12-05-mail-and-mime-parsing.md` (commit
`0be88c8eac6`).

This is the pre-build design review that AGENTS.md requires ("Design review
before build"). It makes no Tower writes. Ballot text and criteria proposals
below are drafts for the orchestrator or the owner to post.

**Binding prior ruling.** The owner retired Jet email support on 2026-10-30
(D-EMAIL1, D-EMAIL-SMTP-SURFACE1, D-EMAIL-SMTP-CONFIG1 and
D-EMAIL-DKIM-CONFIG1; §1). This card's placement question is therefore not a
fresh choice: any option that puts MIME message composition in Core re-opens
that retirement, which is an owner gate (AGENTS.md, "Owner gates"). §6 Q1 is
drafted on that basis.

## 1. Live card state

| Criterion | State | Evidence read this session |
|---|---|---|
| c1: a research note under `Docs/Research` and a ballot settle the library, API and placement; parsing and formatting stay separate from sending and authentication. Proof: `git ls-files "Docs/Research/*mime*"` names the note, and the decision list shows the placement ballot. | **Open, half met** | The note exists and matches the glob. `tower decision list --card 6874` returns `(no decisions match)`, but `decision list` reads only live decisions, so that proves nothing about archived rulings (reach them with `decision show ID` or `why.sqlite`). The archive holds binding rulings on this ground: D-EMAIL1=A and its three siblings (D-EMAIL-SMTP-SURFACE1, D-EMAIL-SMTP-CONFIG1, D-EMAIL-DKIM-CONFIG1) chose a native `core.email`, and the owner then **retired** all four on 2026-10-30. The pre-distillation spec records it (`git show 20be9d938a5:Docs/Spec/syntax-decisions.md`, lines 5794-5798): "Jet ships no email support… neither Core nor the runtime provides SMTP submission, MIME message composition, or DKIM signing." Commit `09d9a10da65` deleted the last email source, `Core/Email/Email.jet`. For media types, D-URL1=A (separate `core.url`/`core.mime`) and D-HTTP-BODY-MAKE1=A (`body_multipart`) are current. No binascii or quoted-printable ruling exists (`why.sqlite` full-text search). |
| c2: parsing handles hostile headers, encodings, size limits and attachment streaming, with no credential or network side effect. Proof: profile `cases`, filter `MIME/hostile_`. | **Open** | No `Tests/Cases/MIME/` directory exists. A filter that matches nothing fails (`Compiler/JetCLI/Source/CLI/TestProfile.jet:252-255`), so the proof cannot pass by accident. |
| c3: canonical quoted-string scanner | Verified | Evidence `dev@c44d083bfd0`; its proof filter was corrected from `Net/URLMIME` to `Network/URLMIME`. |

c1 cannot close until a ballot is posted and decided. Every c2 build step
depends on that ballot, except the preparation work listed in §8.0.

## 2. What exists (code is the authority)

- **`core.net.mime`** (`Core/Net/MIME.jet`, 323 lines)
  - `MIMEError {Syntax, UnterminatedQuote, DuplicateParameter}` at 17-70.
  - `MIME {top, sub, priv parameters: [[String]]}` at 72-142.
  - `parse: fn(text: String) -> MIME MIMEError!` at 155-164.
  - `from_extension` at 172, `extension` at 210, tests from 284.
  - Input is a `String`, so it is UTF-8 only.
  - The grammar is `MediaType` in `Core/Net/Syntax/MIME.jet:14-27`. The helpers are `mime_unquote` (38), `mime_value_text` (60) and `mime_parse_media_type` (76).
  - An RFC 2231 `name*` parameter is kept under its own name, undecoded.
  - Registered in `Compiler/Prelude/CoreSourceParts.tsv:62`, `Compiler/Prelude/CoreUnits.rows:121` and `Compiler/Prelude/Core.rows:222-223` (generated).
- **Quoted-printable already exists, and it is not RFC 2045.**
  - `core.encoding.hex` has `b2a_qp` (`Core/Encoding/Hex.jet:237-258`) and `a2b_qp` (260-294), with a test at 468. Conformance rows: `Tests/Conformance/Corpus/Core/Encoding/Hex/{a2b_qp,b2a_qp}.jet`.
  - It works on `String`, not bytes.
  - It has no 76-column soft wrapping. Python's `binascii.b2a_qp`, which it names as its model, does wrap.
  - It accepts `=\n` but not `=\r\n`.
  - The bound check `i + 2 < raw.len()` leaves a trailing `=\n` in place.
  - It does not encode trailing whitespace before a line break.
  - The research note says Core has no QP codec. That is false (see §4, A5).
- **Base64**
  - `Core/Encoding/Base64.jet` is strict RFC 4648.
  - `decode(text: String, *, allow_whitespace:, allow_missing_padding:)` at 109 and `decode_to(src: [U8], dst: ^[U8])` at 191.
  - It has no incremental (streaming) decoder.
- **Multipart writing only, text fields only**
  - `Core/HTTP/Client.jet`: `client_boundary` at 1915-1943 and `client_multipart` at 1966-1973.
    - Names are percent-escaped for `"`, CR and LF.
    - **Values are written unchecked.**
    - Used at 1719-1722, with the cap `C_CLIENT_UPLOAD_BYTES = 8388608` at 1551.
  - `Core/HTTP/HTTP.jet`: `__multipart` at 734, `multipart_text` at 1036, `body_multipart` at 2952-2956.
  - **Nothing in Core reads multipart.**
  - App uploads (`Core/App/App.jet:8546-8572`, `Upload` at 8569) take the **raw request body**, with the name in the query. They do not use `multipart/form-data`.
- **Readers and streams to copy**
  - `Reader` and `Writer` (`Compiler/Prelude/Traits.jet:285-306`) use `IOError` (`Core/Prelude/Prelude.jet:792-897`).
  - HTTP `Body` implements `Reader` (`Core/HTTP/HTTP.jet:544-574`, `read_bytes … -[Net, State]>`).
  - `TarReader<R: Reader>` (`Core/Archive/Archive.jet:1144-1405`): `next: fn(^self) -> TarEntry? IOError!` at 1221, `impl Reader` for the current entry at 1358, constructor at 1419, error helpers at 1129-1135.
  - `JSONPull<R>` (`Core/Encoding/Stream.jet:225`, `next … -[IO, Time.Wait]> DataEvent? EncodingError!` at 253), with `AllocationBudget` at 32-47.
- **Limits and errors to copy**
  - `EncodingLimits` (`Core/Encoding/Encoding.jet:311-330`, `safe()`).
  - `EncodingError` and `EncodingErrorKind {Syntax, Truncated, Unsupported, Limit, IO, State}` and `EncodingFormat` (99-137). `EncodingFormat` has no MIME or mail member.
  - XML uses both: `EncodingLimits` for the stream plus `XMLLimits` (`Core/Encoding/XML.jet:103-133`).
  - XML also has its own `#Error XMLError {kind: XMLReason, byte_offset, line, column, path, reason}` with Display, Debug and Transient (24-80) and `XMLReason` (88-101).
- **core.grammar works on text only.**
  - `Core/Grammar/Runtime.jet` decodes code points (`code_point_at` at 41, `lexer_match_to` at 336-344). `GRAMMAR_MAX_DEPTH: 10000` at 354.
  - Generated `parse` starts at the grammar's first parser rule (`Core/Grammar/Grammar.jet:532-537`).
- **The grammar perf pair is stale.** `Tools/Perf/GrammarPair/MIME/Grammar/main.jet:11-24` says it copies `MediaType`. It still carries the old `QUOTED: '"' [^";]* '"'` and calls `mime_ascii_lower`, which does not exist.
- **Hosts and charsets**
  - `core.net.url` has a private Punycode host canonicalizer with no IDNA mapping (`Core/Net/URL.jet:1103-1201`).
  - The only charsets in Core are UTF-8 and `core.text.decode_latin1` (`Core/Text/Text.jet:421-436`).
- **Dates:** HTTP has a private IMF-fixdate formatter (`Core/HTTP/Server.jet:3369-3387`). Core has no RFC 5322 `date-time` reader.
- **Layers and registries**
  - The layer table is `Core/package.jet:7-12`. `core.net.*` is the system layer.
  - Each module is listed by hand in `Compiler/Prelude/CoreUnits.rows`: `namespace_only` at 22, `core.net.mime` at 121.
  - `Compiler/Prelude/Core.rows` is generated by `jet Tools/Agent/CoreRows.jet --write|--check`.
  - `Compiler/JetFoundation/Source/Rings/RingLayer.jet` holds:
    - dependency rows 15-131 (92: `core.net.url` → `core.net.mime`);
    - `jet_ring_is_namespace_only` 133-137, which duplicates `CoreUnits.rows:22` with no guard;
    - the layer list at 173;
    - the helper layer at 202.
  - The signature listing is in `Docs/Spec/Reference/core-library.md` between the `CORE FUNCTION SIGNATURES` markers (987-4441; `core.net.mime` at 3050-3056), guarded by `Tests/Guards/core_declarations.jet:546`.
  - The module list is at `Docs/Spec/architecture.md:94`.
  - The conformance corpus is `Tests/Conformance/Corpus/Core/Net/MIME/*.jet`, checked by `jet Tools/Agent/CoreSurfaceLedger.jet --check`. Its modes are `--write`, `--check`, `--core-api-release-check` and `--hostile-fixtures`.
  - Private parts follow the `core.net.tls` pattern: public `Core/Net/TLS.jet` plus `Core/Net/TLS/*.jet` rows (`CoreSourceParts.tsv:64-75`).
- **Batteries** (`Jetpack/Provider/Batteries/*`)
  - Each is a thin single-file façade of at most about 665 lines.
  - They are embedded and listed by hand in `Jetpack/Provider/Batteries/BatteryCatalog.jet:33-71` (`env_battery_packages` at 74).
  - Core cannot depend on a battery.
- **Neighboring commitments, and their conflict with the email retirement**
  - Two sources put mail *sending* in the Core `app` module:
    - the web-app proposal that D-WEBAPP-SHAPE1 ratified (`Docs/Proposals/2026-11-13-web-app-framework-shape.md`, about lines 3577-3594 and 5628): `app.mail(to:, subject:, body:, link:)` and `.mail(app.smtp(...))`. The D-WEBAPP-SHAPE1 record itself never mentions mail; its ruling is "The shape in the proposal", so the `app.mail` claim rests on the proposal text, not on a mail ruling;
    - card 6826 c4 (`app.mail` sends through `.mail(transport, from:)`) and c12 (a Message-ID from the run key).
  - Both conflict with the owner's 2026-10-30 retirement ("neither Core nor the runtime provides SMTP submission, MIME message composition, or DKIM signing"; §1). Which one stands is an owner question; this review does not treat `app.mail` as ratified.
  - The peer audit `Docs/Audits/2026-12-05-corelib-peer-audit.md:129-136` (G3) recommends keeping *sending* out of Core, which agrees with the retirement.

## 3. Strongest existing solutions (sources)

| Solution | What it gets right | What it got wrong (documented) |
|---|---|---|
| Go `net/mail`, `mime`, `mime/multipart`, `mime/quotedprintable` (pkg.go.dev) | Separate packages for each concern. `mime.WordDecoder` has a `CharsetReader` hook, so unknown charsets are the caller's choice. The multipart reader has the shape `NextPart() (*Part, error)`, where the part is an `io.Reader`. | **CVE-2023-24536** (GO-2023-1705): no caps on parts and headers. Caps were added afterwards as GODEBUG `multipartmaxparts=1000` and `multipartmaxheaders=10000`. **CVE-2023-45290** (GO-2024-2599, go.dev/issue/65383): form parsing read whole unbounded lines into memory. **CVE-2025-61725** (GO-2025-4006, go.dev/issue/75680): `ParseAddress` took quadratic CPU on domain literals. |
| Python `email` with `policy.default` (docs.python.org/3/library/email.policy.html) | A policy object carries the strictness choices. Parse anomalies are collected in `msg.defects` and are not fatal. It has a header registry. | **CVE-2023-27043** (cpython#102988): `parseaddr`/`getaddresses` misread specials, which bypassed domain checks. **CVE-2024-6923** (cpython#121650): header newlines were not quoted on serialize, which allowed injection. **CVE-2025-1795** (cpython#100884): address-list folding encoded the separating comma. |
| Apache mime4j `MimeConfig` (james.apache.org/mime4j) | Explicit limits: `maxLineLen 1000`, `maxHeaderCount 1000`, `maxHeaderLen 10000`. It is event-driven (`ContentHandler`) and builds a DOM on top. | `maxContentLen -1` (unlimited) and `strictParsing false` are the defaults. A finite-by-default policy must not copy these. |
| busboy (Node, github.com/mscdex/busboy) | Streaming form-data with per-dimension limits: `fieldNameSize 100`, `fieldSize 1 MiB`, `headerPairs 2000`. It warns that `filename` is client-supplied. | `fields`, `fileSize`, `files` and `parts` default to Infinity. `defParamCharset latin1`. |
| Rust `mail-parser` (Stalwart, github.com/stalwartlabs/mail-parser) and `mailparse` | Zero-copy parse over bytes, with values borrowing the input. Wide charset decoding. | The wide charset table is a large dependency. Jet has no equivalent table (I6 and I8 cost). |
| MimeKit and MailKit (.NET) | The strongest tolerant parser in wide use. `ParserOptions` exposes compliance and depth knobs. | Depth defaults were not re-verified this session. No numbers are cited here. |
| **PortSwigger, "Splitting the email atom"** (Gareth Heyes, Black Hat USA 2024; portswigger.net/research/splitting-the-email-atom) | It is the threat model, not a library. | Parsers that decode RFC 2047 encoded-words inside an addr-spec turn `=?x?q?…=40…=3e=00?=@victim` into a different routed address: this broke GitHub, Zendesk and GitLab domain checks. The Ruby `mail` gem decodes **UTF-7** in encoded-words. Unbalanced comments and `%`/`!` source routes split addresses in Postfix and Sendmail. |
| Standards | RFC 5322 (2.1.1: lines ≤998 plus CRLF; 3.4: address grammar; 4: obs forms), RFC 6532 (UTF-8 headers), RFC 2045 (6.7: QP, 76 columns), RFC 2046 (5.1.1: boundary of 1-70 characters), RFC 2047 (5: no encoded-word in an addr-spec or a quoted-string), RFC 2231 (continuations and charset parameters), RFC 2183 (Content-Disposition), RFC 7578 (4.2: `filename` is not a path; 4.7: no Content-Transfer-Encoding in form-data), RFC 9110 and 9112 (HTTP forbids obs-fold; RFC 5322 allows folding). | |

The research note covers Go, Python, mail-parser, mailparse, mime4j and
MimeKit. It is missing CVE-2023-45290, CVE-2025-61725, CVE-2025-1795 and the
PortSwigger research. These four are the strongest evidence for three design
rules below: a window-bounded boundary scanner, a non-backtracking address
scanner, and no decoding of encoded-words inside an address.

## 4. Adversarial review of the note's claims

**A1. "Option B: Core holds the shared pieces, and a first-party `mail`
package holds the message model" (the note's Q1 lean). Its premise is right
to keep composition out of Core, but its reasoning misses the binding
ruling.**
- The 2026-10-30 retirement already decides that Core provides no MIME message composition (§1). Neither the note nor its Q1 options cite it.
- The case for a Core *formatter* rests on `app.mail` sending (the D-WEBAPP-SHAPE1 proposal text and card 6826 c4 and c12; §2). If the owner re-opens the retirement for `app.mail`, sending needs, inside Core:
  - a header formatter that refuses injection (CVE-2024-6923);
  - address syntax for `to:` and `from:`;
  - RFC 2047 encoding for a non-ASCII subject;
  - a `multipart/alternative` writer for `body:` plus `link:`;
  - a Message-ID formatter.
  In that case Core cannot import a battery, so under B, Core would hold a second private formatter beside the battery's model. That is two mechanisms for one meaning (I8).
- If the retirement stands, no Core formatter is needed for mail, and only parsing is in question.
- No battery is precedent for a hostile-input engine with its own case suite. Every battery is a thin façade embedded by hand in `BatteryCatalog.jet`.
- **Verdict:** the hostile-input *parser* belongs in Core whichever way Q1 goes (its consumers are Core HTTP and user code). Whether a *formatter* joins it depends only on whether the owner re-opens the retirement (Q1). A battery adds nothing that the ballot needs.

**A2. "HTTP needs a multipart reader, so the framing belongs in Core."
Premise false today.**
- No Core code reads multipart. App uploads use raw bodies (`Core/App/App.jet:8546-8572`).
- The real Core consumers are the *writers*: `client_multipart` and `body_multipart`, which duplicate framing and leave values unchecked.
- The conclusion still holds, for a different reason: one framing writer for mail and form-data, and one reader that any `Reader` (including HTTP `Body`) can feed.
- Note that form-data is a *dialect*, not the same format:
  - RFC 7578 §4.7 forbids a Content-Transfer-Encoding.
  - Names use the WHATWG percent-escape, not RFC 2231.
  - A `_charset_` field exists.
- So the right design is one framing core with a dialect choice, not one reader that treats both formats alike.

**A3. "Pure: no network, no clock" for streaming. Imprecise.**
- A reader generic over `R: Reader` gets its effects from `R`: HTTP `Body` carries `-[Net, State]`.
- The claim that can be proven is narrower:
  - Functions over `[U8]` are `-[]>`.
  - The reader adds no effect beyond its source's I/O.
  - The reader adds no `Time.Wait`, unlike `JSONPull`'s `-[IO, Time.Wait]>`.
  - The formatter over a `Writer` adds no effect beyond the writer's.
- c2's "no credential or network side effect" can then be proven at compile time on every tier: the hostile fixtures call the byte-slice API from functions declared `-[]>` (§7, case 12). A run alone is weaker evidence.

**A4. "Q2: grammars (core.grammar) rather than hand-written parsers."
Partly refuted.**
- core.grammar decodes code points from a `String` (`Core/Grammar/Runtime.jet:41`, `336-344`). Raw 8-bit or non-UTF-8 header bytes and binary bodies cannot reach it.
- `GRAMMAR_MAX_DEPTH` (10000) is far too deep for attacker-nested comments.
- Byte framing must be hand-written over `[U8]`: lines, CRLF/LF, folding, field splitting, boundary scanning and transfer decoding.
- Grammars apply only to validated text values: media type, disposition, address list, msg-id.
- Comment nesting is enforced by a bounded, quote-aware pre-scan with its own depth cap (`max_comment_depth`).
- This is an implementation detail inside approved scope (AGENTS.md "Within approved scope, decide implementation details yourself"), so it comes **off** the ballot.

**A5. "Core has no quoted-printable codec." False.**
- `core.encoding.hex.b2a_qp` and `a2b_qp` exist and do not conform to RFC 2045 (see §2).
- Adding an RFC codec beside them would give two QP meanings (I8).
- The cutover must delete the hex pair and repoint its conformance rows, or the ballot must keep them as declared binascii wrappers over the one codec (§6, Q4).

**A6. "One scanner per syntax."**
- Correct, and c3 already enforced it for the quoted-string scanner.
- Content-Disposition (`token *(";" param)`) has no `/subtype`, so it cannot reuse the `MediaType` first rule.
- A second grammar literal that copies `QUOTED`/`OPEN`/`BARE` would let the scanners drift apart.
- **Rule:** generalize the one `MediaType` grammar's head to `TOKEN ("/" TOKEN)?`. The Jet wrappers require a subtype for media types and forbid one for dispositions. Refresh the stale perf pair in the same change.

**A7. "Errors in two voices" (a `Display` for users, a `Debug` for
developers). Correct.** The shape to copy is `XMLError` with `XMLReason`
(Display, Debug, Transient always false).

**A8. "Bounded: one limits record with finite defaults." Correct but
underspecified.**
- mime4j, Go and busboy all shipped some infinite defaults. Every field must be finite unless it is an explicit `None`.
- The scanner must bound memory *structurally*, not only through limits.
- The CVE-2023-45290 class means a boundary search must never buffer a whole line. It needs a sliding window of `len("\r\n--") + boundary + 2` bytes, plus the chunk buffer.

**A9. "Never guess a charset." Correct, but missing two edges.**
- (a) **UTF-7** must never be decoded in a structured field, whatever later charset support appears (PortSwigger).
- (b) `iso-8859-1` labels: WHATWG maps them to windows-1252, which Core lacks. Decoding them as strict Latin-1 differs from browsers for 0x80-0x9F. The owner must choose (Q3).

**A10. "Tree view on top of the event reader" (Q3 lean B). Correct.**
- `TarReader` is the ratified Core precedent (D-CORE-TARSTREAM1=A).
- One gap: `Reader` returns `IOError`, so a typed mail failure in mid-body (bad base64, decoded-bytes limit) would degrade to `IOError.InvalidInput`.
- **Rule:** the reader latches the first typed `MailError` (the `JSONPull` "terminal" pattern). `read_bytes` maps it to `IOError` with a codec context. The next `next()` call re-raises the typed error.

**A11. Note omissions that the build must still cover**
- Duplicate singleton fields (`From`, `Content-Type`, `Content-Transfer-Encoding`) give a named outcome. They are not silently "first wins".
- An encoded-word inside a quoted-string or an addr-spec is left literal and recorded as a defect (RFC 2047 §5).
- A boundary longer than 70, or one that is a prefix of an outer boundary, is refused.
- A missing close delimiter gives a `Truncated` outcome, and the parts read so far stay readable.
- `message/rfc822` and nested multipart count toward `max_depth`.
- A form-data `filename` is returned raw and never used as a path (RFC 7578 §4.2). A separate safe-name accessor strips directories, NUL and control characters.
- An address domain reuses the one host canonicalizer in `core.net.url` (Punycode with no IDNA map). Exposing it is a private-part change, not a public API.
- A Date header stays raw text in this card. An RFC 5322 `date-time` reader belongs in `core.time` and would absorb the private HTTP date code (`Core/HTTP/Server.jet:3369-3387`, `Core/HTTP/Client.jet:2702`). That is a follow-up, not part of c2.

## 5. Verdict

1. **Research note:** keep it and add an addendum (dated findings, no rewrite):
   - The 2026-10-30 email retirement is cited, and the Q1 lean is restated against it (A1).
   - The multipart premise is corrected (A2).
   - The QP statement is corrected (A5).
   - Q2 is resolved as an implementation detail (A4).
   - The missing CVEs and PortSwigger are added (§3).
2. **Placement (recommend, carries out the retirement):** one Core module `core.net.mail` for *parsing* only: message and head parsing, the multipart reader and RFC 2047/2231 word decoding, beside `core.net.mime`, with private parts under `Core/Net/Mail/`.
   - It is `namespace_only` so it does not depend on `core.net` sockets.
   - It adds no battery.
   - It composes no mail message. The HTTP form-data writers (`client_multipart`, `body_multipart`) stay HTTP's, under the current D-HTTP-BODY-MAKE1=A, and share one private framing part with the reader.
   - A mail formatter (`MailWriter`, Message-ID, RFC 2047 encoding) enters Core only if the owner re-opens the 2026-10-30 retirement (Q1 C). The `app.mail` conflict (D-WEBAPP-SHAPE1's proposal text, 6826 c4/c12) goes to the owner with that question.
3. **API (recommend):** a pull reader in the `TarReader` shape, plus a tree over `[U8]` built on the reader. One `MailError` type and one `MailLimits` type. Non-fatal anomalies go in a defect list (the Python policy model), not in errors. A writer over `Writer` exists only under Q1 C.
4. **I8 cutovers are binding** (§8): the hex QP pair, the HTTP client and HTTP multipart writers (onto the one framing part), and the stale MIME perf pair.
5. **No new syntax, keywords or sigils.** No new diagnostics (this is library code; I4 is untouched). Everything runs on all tiers through the shared Core source (I9).
6. **Gate:** nothing in §8.1 onward lands before the ballot is decided. The module name, public type names and the QP disposition are owner gates, and so is any re-opening of the email retirement.

## 6. Ballot draft (for the orchestrator or the owner to post; one ballot, four questions)

The API sketches use only forms already in Core source (generic `<R: Reader>`,
`^^R` inputs, defaulted record arguments, `T E!`, `T?`). They show shape only;
names are decided by the ballot.

```text
reader: fn<R: Reader>(input: ^^R, limits: MailLimits{MailLimits.safe()}) -> MailReader<R> MailError!
MailReader.next: fn(^self) -> MailPart? MailError!      // reader yields the current part's decoded bytes
parse: fn(input: [U8], limits: MailLimits{MailLimits.safe()}) -[]> Message MailError!
addresses: fn(text: String) -[]> [AddressItem] MailError!
writer: fn<W: Writer>(output: ^^W) -> MailWriter<W>     // only under Q1 C; refuses CR, LF, NUL in names and values
```

**Q1: How much of mail and MIME handling does Core carry, given the
2026-10-30 retirement?**

This is not a fresh placement choice. D-EMAIL1=A and its three siblings chose
a native `core.email`; the owner retired all four on 2026-10-30 ("Jet ships no
email support… neither Core nor the runtime provides SMTP submission, MIME
message composition, or DKIM signing"). Options A and B carry out that
retirement. Options C and D **re-open** it, which only the owner can do
(AGENTS.md, "Owner gates"); either one must be posted with `--supersedes` on
the retired records' successor, or as an explicit owner retirement of the
retirement.

| Option | Description |
|---|---|
| **A (recommended; carries out the retirement)** | Parsing only: `core.net.mail` in Core holds message and head parsing, the multipart reader and RFC 2047/2231 word decoding. `core.net.mime` keeps media types and gains disposition parsing on the shared grammar. No mail formatter. The HTTP form-data writers stay HTTP's (D-HTTP-BODY-MAKE1=A) and share one private framing part with the reader. |
| B (carries out the retirement, narrowest) | Nothing mail-specific in Core: only `core.net.mime` disposition parsing and a form-data multipart reader for HTTP. Message, address and encoded-word parsing stay out of Jet. |
| C (**re-opens** the retirement) | `core.net.mail` in Core: parse, format, multipart and words, so `app.mail` (D-WEBAPP-SHAPE1's proposal text, 6826 c4/c12) has one Core formatter. |
| D (**re-opens** the retirement) | Parsing in Core as in A, plus a first-party `mail` battery for the message model and formatting (the note's lean). |

Trade-offs:
- A gives c2's hostile-input parser one Core home and conforms to the retirement. It must be added to `namespace_only` in both `CoreUnits.rows:22` and `RingLayer.jet:133-137`. `app.mail` (6826) stays in conflict with the retirement until the owner rules on it.
- B is the smallest surface, but user programs that read mail (support inboxes, bounce handling) get no hostile-input parser, and c2's address and encoded-word classes have nothing to test.
- C has one engine for `app.mail` and parsing, at the cost of reversing an owner ruling six weeks old.
- D still ships email support (a first-party battery is Jet), so it re-opens the retirement too. Core cannot import a battery, so `app.mail` would need a second private formatter (A1, I8).
- A top-level `core.mail` in the system layer (a placement variant of A or C) avoids the `namespace_only` step but breaks the `core.net.mime` sibling layout and needs a layer row in `Core/package.jet`.

Edge cases:
- The form-data dialect shares the framing under every option.
- Under D, the battery cannot be used by `app`.
- Under A or B, 6826 c4 and c12 need an owner ruling of their own; this ballot does not settle them.

**Q2: API shape.**

| Option | Description |
|---|---|
| **A (recommended)** | Pull reader (`TarReader` shape) plus a tree over bytes, plus a writer only under Q1 C. Errors are `MailError {kind: MailReason, byte_offset, part, field, reason}` in the `XMLError` shape. A defect list carries non-fatal outcomes. Limits are `MailLimits.safe()`, all finite. |
| B | Tree only. |
| C | `EncodingError` with a new `EncodingFormat` member instead of `MailError`. |

Trade-offs:
- B cannot stream attachments, which c2 requires.
- C reuses one error type, but `EncodingErrorKind` has no address, boundary, charset or injection reasons, so callers would match on text.

Proposed defaults:

| Limit | Default | Source |
|---|---|---|
| Header line | 998 bytes | RFC 5322 §2.1.1 |
| Unfolded field | 16 KiB | mime4j uses 10000 |
| Fields per head | 1000 | mime4j |
| Bytes per head | 256 KiB | |
| Parts | 1000 | Go |
| Depth | 16 | |
| Comment depth | 32 | |
| Encoded-word output per field | 64 KiB | |
| Decoded bytes per message | 64 MiB | HTTP body cap parity |
| Message bytes | 64 MiB | |

Each limit can be an explicit `None` as the expert opt-in.

**Q3: Charset policy for words, parameters and text bodies.**

| Option | Description |
|---|---|
| **A (recommended)** | Decode `us-ascii`, `utf-8` and `iso-8859-1` (strict Latin-1). Any other label returns the raw bytes plus the label as a named outcome. UTF-7 is never decoded in structured fields. |
| B | A, plus the WHATWG label map (`iso-8859-1`/`us-ascii` → windows-1252). This needs a windows-1252 table in `core.text`. |
| C | The full WHATWG Encoding standard in Core, as a separate card. |

Edge cases:
- Bytes 0x80-0x9F differ between A and B.
- Invalid UTF-8 in a structured field is refused, and the raw bytes are kept.

**Q4: The one quoted-printable codec.**

| Option | Description |
|---|---|
| **A (recommended)** | An RFC 2045 byte codec (streaming decoder and encoder) in core.encoding. Delete `core.encoding.hex.b2a_qp`/`a2b_qp` and their conformance rows (greenfield). |
| B | Keep the hex pair as declared binascii-compatible wrappers over the one codec (fixing wrapping, CRLF and trailing `=`). |
| C | QP private to `core.net.mail`, with hex fixed in place. |

Trade-offs:
- A has one spelling.
- B keeps Python binascii parity at the cost of two spellings for one meaning.
- C hides a general codec.

No binascii-parity or quoted-printable ruling exists on `core.encoding.hex`: a `why.sqlite` full-text search for binascii and quoted-printable finds none, so Q4 is a fresh question.

**Not on the ballot (implementation details):**
- grammar versus hand-written split (A4);
- scanner window (A8);
- the error latch (A10);
- boundary policy: the form-data writer (and, under Q1 C only, the mail writer) uses a caller-supplied boundary for binary parts and a deterministic boundary containing `=_` only when every leaf is base64 or QP, since `=_` cannot occur in either encoding (RFC 2045 §6.7).

## 7. Criteria gaps (proposals for the orchestrator or the owner to attach to 6874; nothing is narrowed)

The existing c1 and c2 text stays as written. c1 asks that parsing and formatting stay separate from sending and authentication; it does not require a Core mail formatter. Under Q1 A or B, the ballot records that mail formatting is not in Core, and that record is the c1 evidence. Proposed additional criteria:

1. **I5:** a golden example plus `.out` that parses one message with an attachment (and, under Q1 C only, formats it), on every tier the golden suite runs. Placement: `Examples/Network/` keeps its non-HTTP lessons flat (`URLMIME.jet`, `TLSPeerIdentity.jet`) and groups only HTTP and browser lessons in subfolders (`Examples/Network/README.md`), so the flat `Examples/Network/MailMessage.jet` matches the area's layout. Its `Examples/Network/README.md` entry goes in the `## Lessons` list in alphabetical order, between `IPSpecialProfile` and `NetworkProjection`.
2. **Injection:** the HTTP form-data writer refuses CR, LF and NUL in field names and values. Under Q1 C only, the mail formatter does the same and folds address lists without encoding separators (CVE-2024-6923, CVE-2025-1795).
3. **I8 cutover:**
   - one QP codec (per Q4);
   - `Core/HTTP/Client.jet` `client_boundary` and `client_multipart` and `Core/HTTP/HTTP.jet` `body_multipart` use the shared multipart writer;
   - `Tools/Perf/GrammarPair/MIME` matches `Core/Net/Syntax/MIME.jet`.
4. **Registry consistency:** `CoreRows --check`, `CoreSurfaceLedger --check`, `core_declarations` and `jet check --keep-going` are all clean with the new module.

Follow-ups, not part of 6874 (separate cards if the owner wants them):
- an RFC 5322 `date-time` reader in `core.time` that absorbs the HTTP date code;
- a WHATWG Encoding card (if Q3 is not C);
- a G7 perf cell comparing mail parsing against Go `net/mail` and Python `email`.

The hostile classes that c2 needs, named as cases (§8.4). Each runs O0, O1,
O2, AOT and web, with steps following
`Tests/Cases/ControlAndData/failure_rails_match_comptime_aot_jit_and_web.case`:

| # | Case | Class and source |
|---|---|---|
| 1 | `hostile_header_limits` | 999-byte line, 1001 fields, 257 KiB head |
| 2 | `hostile_header_injection_is_refused_when_formatting` | CVE-2024-6923. Under Q1 A or B it exercises the HTTP form-data writer; under Q1 C, the mail formatter too |
| 3 | `hostile_encoded_word_in_address_is_not_decoded` | PortSwigger, RFC 2047 §5 |
| 4 | `hostile_address_lists` | CVE-2023-27043 specials, CVE-2025-61725 domain literal, comment depth 33, unbalanced `(` |
| 5 | `hostile_multipart_part_and_header_caps` | CVE-2023-24536 |
| 6 | `hostile_multipart_long_line_stays_bounded` | CVE-2023-45290 |
| 7 | `hostile_boundary_rules` | 71-character boundary, nested prefix, missing close, preamble and epilogue |
| 8 | `hostile_transfer_encodings` | Bad base64, QP `=\r\n` and trailing `=`, decoded cap, unknown CTE, CTE in form-data |
| 9 | `hostile_charsets` | UTF-7 refused, unknown label returns raw, invalid UTF-8 in a structured field |
| 10 | `hostile_duplicate_singleton_fields` | |
| 11 | `hostile_form_data_filename_is_not_a_path` | RFC 7578 §4.2: `../`, `C:\`, NUL |
| 12 | `hostile_parsing_has_no_side_effects` | Entry functions declared `-[]>` call parse and addresses (and, under Q1 C, format); compiling and running on every tier proves no Net, FS, Env, Exec, FFI, Rand or Time effect |
| 13 | `hostile_attachment_streams_in_bounded_memory` | A generator `Reader` feeds a 32 MiB base64 attachment; the reader yields bounded chunks. The bound is asserted through `AllocationBudget` (`Core/Encoding/Stream.jet:32-47`) if it applies to this path. W4 confirms this before writing the case and must not claim a memory bound it did not assert. |

## 8. Binding cutover and implementation plan

Rules for every brief:
- No Tower writes.
- No card numbers or decision IDs in code, tests or comments.
- Build output stays outside the repo.
- A compiler or Core rebuild (`jet build --profile dev Compiler -- --rebuild-core`) runs only under the one-heavy-job atomic `mkdir` lock. `jet check` needs no lock.
- Workers on disjoint files share one worktree.
- At most 3 run at once. Each worker runs only its filtered tests.
- The guard step is `jet test Tests/Guards`. AGENTS.md names a `guards` profile of `jet test Compiler`, but `Compiler/package.jet` has no `guards` profile; A19 of `Docs/Audits/2026-12-14-corelib-peer-gaps-review.md` records the mismatch and routes it to an owner card.
- The plan is written for the widest outcome, Q1 C. Under Q1 A (recommended), drop `Core/Net/Mail/Format.jet`, `MailWriter`, the msg-id formatter and the mail dialect of the multipart writer; the form-data writer cutover and every parser item stay. Under Q1 B, drop `core.net.mail` and its address, word and message-tree work as well, keeping only the `core.net.mime` disposition work, the form-data reader and writer cutover, the QP codec and the perf pair.

### 8.0 Before the ballot (may start now)

- **P1, research note addendum (one writer):** `Docs/Research/2026-12-05-mail-and-mime-parsing.md`. Append a dated "Review findings" section with A1, A2, A4, A5 and the §3 CVE rows, and amend the Q1 lean text. Verify with `jet Tools/Agent/AgentDocFlags.jet --policy-only` and `git ls-files "Docs/Research/*mime*"`.
- **P2, perf pair refresh:** `Tools/Perf/GrammarPair/MIME/Grammar/main.jet:11-24`. Copy the current `MediaType` literal from `Core/Net/Syntax/MIME.jet:14-27` and replace `mime_ascii_lower` with the helper the current source uses. Verify with `jet check Tools/Perf/GrammarPair/MIME`. (P2 is redone in W3 if W3 changes the grammar head. Better: let W3 own it and skip P2.)
- **Corpus drafting:** hostile inputs for §7 are written in scratch only, outside the repo.

### 8.1 S0: spine (serial, one worker, first after the ballot)

S0 owns every registry and the shared declarations, so the parallel workers
never touch the same file.

- `Compiler/Prelude/CoreUnits.rows`
  - Add `core.net.mail` to the `namespace_only` list at line 22.
  - Add `source_module core.net.mail path Core/Net/Mail.jet alias core_core_net_mail types { … }` after line 121.
  - If Q4=A: add the codec module row beside line 80 and remove the hex QP exports if the row lists them.
- `Compiler/Prelude/CoreSourceParts.tsv`: after line 62, add the private parts:
  - `Core/Net/Mail/Head.jet`
  - `Core/Net/Mail/Address.jet`
  - `Core/Net/Mail/Multipart.jet`
  - `Core/Net/Mail/Words.jet`
  - `Core/Net/Mail/Format.jet` (Q1 C only)
  - `Core/Net/Syntax/Mail.jet`
  - Owner for all of them is `core.net.mail`, following the TLS rows at 64-75.
- `Compiler/JetFoundation/Source/Rings/RingLayer.jet`
  - Dependency rows near 92: `core.net.mail` → `core.net.mime`, `core.encoding.base64` (and the QP module), `core.text`, `core.net.url`.
  - Add `"core.net.mail"` to `jet_ring_is_namespace_only` at 133-137.
  - Layer list at 173.
  - Helper layer at 202 (`| "core.net.mail" -> Alloc`).
- `Compiler/Prelude/Core.rows`: regenerate only with `jet Tools/Agent/CoreRows.jet --write`, never by hand.
- `Core/Net/Mail.jet` (new): the public types only.
  - `MailLimits` with `safe()`.
  - `MailReason` and `#Error MailError` with Display, Debug and Transient, copying `Core/Encoding/XML.jet:24-101`.
  - `MailDefect`, `Field`, `Head`, `Address`, `AddressItem`, `MailPart`.
  - Private hook signatures that W1-W3 implement.
- `Core/Net/Mail/Head.jet` (new): the byte-level head framer, which both W2 and W3 consume:
  - CRLF/LF lines, obs-fold unfolding with a defect, the line, field and head caps, splitting at the first `:`, and refusal of NUL and of a bare CR.
- Docs:
  - `Docs/Spec/Reference/core-library.md`: a `core.net.mail` section after 3056 inside the signature block (987-4441). If Q4=A, remove the hex QP lines.
  - `Docs/Spec/architecture.md:94`: the module list.
- Verify:
  - `jet Tools/Agent/CoreRows.jet --check`
  - `jet check Core --keep-going`
  - the dev rebuild (under the lock)
  - `jet test Tests/Guards`
  - `jet Tools/Agent/CoreSurfaceLedger.jet --check`, which fails until W1-W3 add rows; record that failure as expected.

### 8.2 Parallel phase (three workers, disjoint files, after S0 lands in the worktree)

**W1: codecs and words.**
- Files:
  - the QP codec module per Q4 (if A: a new file under `Core/Encoding/`, with its path fixed by S0's row);
  - `Core/Encoding/Hex.jet:237-294` and the test at 468 (delete under A, wrap under B);
  - `Core/Encoding/Base64.jet`, adding an incremental decoder beside `decode_to` at 191 (no new public name unless the ballot approves one);
  - `Core/Net/Mail/Words.jet`;
  - `Tests/Conformance/Corpus/Core/Encoding/Hex/{a2b_qp,b2a_qp}.jet` (delete or repoint);
  - new rows under `Tests/Conformance/Corpus/Core/Encoding/<Codec>/`.
- Content:
  - RFC 2045 QP: bytes, 76 columns, `=\r\n` and `=\n`, trailing whitespace, streaming.
  - RFC 2047 words: decoding (and encoding, under Q1 C only); never inside an addr-spec or a quoted-string; output cap; only the Q3 charsets; UTF-7 refused.
  - RFC 2231: continuations in order, dedup with `MIMEError.DuplicateParameter` semantics, charset and language.
- Verify:
  - `jet check Core --keep-going`
  - `jet test Tests/Guards`
  - `jet Tools/Agent/CoreSurfaceLedger.jet --check`
  - module `#Test`s through the dev rebuild (under the lock)

**W2: multipart framing and the HTTP writer cutover.**
- Files:
  - `Core/Net/Mail/Multipart.jet`;
  - `Core/HTTP/Client.jet:1915-1943`, `1966-1973` and the call at `1719-1722` (keep the cap at 1551);
  - `Core/HTTP/HTTP.jet:734`, `1036`, `2952-2956`.
- Content:
  - Window-bounded boundary scanner (A8).
  - Boundary of 1-70 characters with the nested-prefix check.
  - Part, depth and header caps through S0's head framer.
  - A `TarReader`-shaped reader with the A10 error latch.
  - A writer with the form-data dialect (plus the mail dialect under Q1 C only). Names in form-data use the current WHATWG escape, so existing HTTP output stays byte-identical. Values are now checked.
  - The boundary policy from §6.
- Verify:
  - the golden output for `Examples/Network/HTTP/HTTPMessageValues.jet` is unchanged (its `.out` line 20 shows the multipart value): `jet test Compiler --profile golden Network/HTTP/HTTPMessageValues`
  - `jet check Core --keep-going`
  - `jet test Tests/Guards`
  - the HTTP module tests through the dev rebuild (under the lock)

**W3: structured fields, addresses, the message tree (and, under Q1 C only, formatting).**
- Files:
  - `Core/Net/Mail/Address.jet`, `Core/Net/Syntax/Mail.jet`, and `Core/Net/Mail/Format.jet` under Q1 C only;
  - `Core/Net/Syntax/MIME.jet:14-35` (generalize the head to `TOKEN ("/" TOKEN)?`, A6);
  - `Core/Net/MIME.jet:155-164` (`parse` keeps requiring a subtype) and new disposition parsing next to it, after 164, with tests after 284;
  - `Core/Net/URL.jet:1103-1201` (expose the host canonicalizer as a private part export, with no public name);
  - `Tools/Perf/GrammarPair/MIME/Grammar/main.jet:11-24`;
  - conformance rows under `Tests/Conformance/Corpus/Core/Net/Mail/` and `Tests/Conformance/Corpus/Core/Net/MIME/`.
- Content:
  - The RFC 5322 address-list grammar without obs-route or obs-local-part.
  - A bounded, quote-aware comment pre-scan.
  - Address parts returned already split as `local` and `domain`, so callers never re-split on `@`.
  - Duplicate-singleton outcomes.
  - The tree as a fold over the W2 reader.
  - Under Q1 C only: a formatter that refuses CR, LF and NUL, folds at 78, and never encodes separators, and a msg-id formatter for `app.mail`.
- Verify:
  - `jet test Compiler --profile golden Network/URLMIME` (c3's proof stays green)
  - `jet check Core --keep-going`
  - `jet check Tools/Perf/GrammarPair/MIME`
  - `jet Tools/Agent/CoreSurfaceLedger.jet --check`
  - `jet test Tests/Guards`

### 8.3 Integration (the orchestrator, one build)

- Merge W1-W3 in the worktree, then run one dev rebuild under the lock.
- Run, one command per line:
  - `jet Tools/Agent/CoreRows.jet --check`
  - `jet Tools/Agent/CoreSurfaceLedger.jet --check`
  - `jet Tools/Agent/CoreSurfaceLedger.jet --hostile-fixtures`
  - `jet check --keep-going`
  - `jet test Tests/Guards`
- Compare against the last full-suite baseline: zero new failures.

### 8.4 W4: cases and example (after 8.3; a fourth slot opens when W1-W3 finish)

- Files:
  - `Tests/Cases/MIME/hostile_*.case`, the 13 cases in §7;
  - their `Tests/Cases/MIME/<Pascal>.fixture/` directories, each with `run.jet` and `<name>.out`;
  - `Examples/Network/MailMessage.jet` and `.out`;
  - `Examples/Network/README.md`, adding one entry to the `## Lessons` list between `IPSpecialProfile` (line 14) and `NetworkProjection` (line 15).
- Step template per case (copied from the ControlAndData failure-rails case):
  - `step: jet run -O0 run.jet`, then `-O1`, then `-O2`;
  - `step: jet build run.jet` and `step aot: built`;
  - `step: jet build --target web run.jet` and `step web: node app.js` with `cwd: .jet/build`;
  - each step with `stdout: = <name>.out`.
  - The Archive hostile case `Tests/Cases/Archive/archive_hostile_materialization_limits_are_rejected_by_source_on_all_tiers.case` is the layout reference.
- Verify:
  - `jet test Compiler --profile cases MIME/hostile_` (c2's proof; positional filter, as in `Tools/CI/AgentWorkloads.jet:420`)
  - `jet test Compiler --profile golden Network/MailMessage`
  - the `example_names` and `AcronymPathCase` guards: `jet test Tests/Guards --filter example_names` and `jet test Tests/Guards --filter AcronymPathCase`
  - `jet Tools/Agent/LaneCheck.jet --personal-info`

### 8.5 File ownership matrix (disjointness proof)

| Path | Owner |
|---|---|
| `Compiler/Prelude/{CoreUnits.rows,Core.rows,CoreSourceParts.tsv}`, `RingLayer.jet`, `core-library.md`, `architecture.md`, `Core/Net/Mail.jet`, `Core/Net/Mail/Head.jet` | S0 |
| QP codec file, `Hex.jet`, `Base64.jet`, `Core/Net/Mail/Words.jet`, the Hex and codec conformance rows | W1 |
| `Core/Net/Mail/Multipart.jet`, `Core/HTTP/Client.jet`, `Core/HTTP/HTTP.jet` | W2 |
| `Core/Net/Mail/{Address,Format}.jet`, `Core/Net/Syntax/{Mail,MIME}.jet`, `Core/Net/MIME.jet`, `Core/Net/URL.jet`, `Tools/Perf/GrammarPair/MIME/`, the Net/Mail and Net/MIME conformance rows | W3 |
| `Tests/Cases/MIME/`, `Examples/Network/MailMessage.*`, `Examples/Network/README.md` | W4 |
| `Docs/Research/2026-12-05-mail-and-mime-parsing.md` | P1 |

A worker that finds it needs a file outside its row stops and reports back. It
does not edit that file.
