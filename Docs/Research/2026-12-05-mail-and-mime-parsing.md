# Mail and MIME parsing: library, API and placement

Card #6874, criterion 1. This note prepares the placement ballot for parsing
and formatting mail and MIME data. It is research, not a ballot: it records
what Jet already has, what hostile input a mail parser must survive, how other
libraries draw the lines, and the options the ballot chooses between. Sending
(SMTP, card #6826) and authentication (SASL, OAuth, DKIM signing keys) are out
of scope. The parser described here never opens a socket, reads a credential
or touches the file system.

## What Jet has today

- `core.net.mime` (Core/Net/MIME.jet, with its grammar in
  Core/Net/Syntax/MIME.jet) parses and writes one media type:
  `type/subtype` plus parameters. It is the one RFC 9110 quoted-string
  scanner for parameters. A quoted `;` is text, `\` escapes the next
  character, an unclosed quote is `MIMEError.UnterminatedQuote`, a name given
  twice is `MIMEError.DuplicateParameter`, and an RFC 2231 extended name such
  as `title*` is kept under its own name with its value undecoded. It also
  holds the extension table that `core.http.server` serves static files by.
- `core.encoding.base64` decodes and encodes Base64.
- `core.http.client` writes `multipart/form-data` request bodies. Field names
  follow the HTML form-data convention (`"`, CR and LF percent-encoded), not
  RFC 2231. Nothing in Core reads a multipart body.
- There is no RFC 5322 header or address parser, no quoted-printable codec,
  no RFC 2047 encoded-word decoder, no RFC 2231 continuation or charset
  decoder, and no multipart reader. `core.net` names the SMTP and IMAP ports
  and nothing else about mail.

## The standards in play

|Standard|What it governs|
|---|---|
|RFC 5322|message syntax: header fields, folding, addresses, dates|
|RFC 6532|UTF-8 in header fields (internationalized mail)|
|RFC 2045, 2046|MIME headers, transfer encodings, multipart framing and boundaries|
|RFC 2047|encoded words (`=?charset?B?...?=`) in unstructured headers and phrases|
|RFC 2231|parameter continuations (`name*0`, `name*1`) and charset or language tags|
|RFC 2183|`Content-Disposition` (`attachment`, `filename`)|
|RFC 6838|media type names; a parameter given twice is an error|
|RFC 7578|`multipart/form-data`, the HTTP form upload|
|RFC 9110|`token` and `quoted-string`, shared by HTTP fields and media types|

## Hostile input

Mail arrives from strangers. These are the input classes a parser must
answer with a named outcome rather than a crash, unbounded memory, or a
silently different reading:

1. **Header injection.** A CR or LF inside a value a program formats turns
   one header into two. The formatter must refuse it or encode it, never
   write it through. Python fixed this class in its email generator in 2024
   (CVE-2024-6923).
2. **Folding and line length.** Folded headers may run on without end. A
   parser needs a cap on one logical header line and on all header bytes.
3. **Header count and duplicates.** Thousands of fields, or two `From`,
   `Content-Type` or `Content-Transfer-Encoding` fields. The parser must keep
   them in order and let the reader see a duplicate, not silently keep the
   first or the last.
4. **Address ambiguity.** Comments, quoted local parts, groups and obsolete
   routes let two parsers read different recipients from one field. Python's
   `parseaddr` misread such addresses (CVE-2023-27043). The address parser
   must be strict by default and report what it refused.
5. **Encoded-word abuse.** RFC 2047 words in places the RFC forbids, unknown
   charsets, malformed Base64 or Q-encoding, and many tiny words that expand
   the decoded text. Decoding needs an output cap and a named outcome for an
   unknown charset.
6. **Multipart depth and part count.** Nested `multipart/*` and
   `message/rfc822` parts recurse. Go added caps on multipart parts and
   headers after denial-of-service reports (CVE-2023-24536). A parser needs a
   depth cap and a part-count cap.
7. **Boundary confusion.** A boundary that also appears in the body, a
   boundary longer than RFC 2046's 70 characters, a missing closing
   delimiter, and preamble or epilogue text. Each needs a defined reading.
8. **Transfer-decoding size.** Base64 and quoted-printable bodies are
   decoded on the way out. The decoded size must count against the limit,
   and an attachment must stream to its consumer instead of being held whole.
9. **Charset tricks.** A declared charset that does not match the bytes,
   UTF-7, NUL bytes, and bare 8-bit text in headers. The parser reports
   raw bytes plus the declared charset. It never guesses.
10. **Parameter tricks.** RFC 2231 continuations out of order or with gaps,
    mixed plain and extended forms of one name, and percent escapes that
    decode to control bytes. The media-type layer already gives each of
    these an explicit outcome at the quoted-string level (see above).

## How other libraries draw the lines

- **Go** splits the work into `net/mail` (headers and addresses),
  `mime` (media types and encoded words) and `mime/multipart` (streaming
  parts). `mime.ParseMediaType` refuses a duplicate parameter, and
  `multipart.Reader.NextPart` streams each part as an `io.Reader`. Limits
  were added after the fact, as GODEBUG settings.
- **Python** has one `email` package with policy objects that choose strict
  or compatible parsing. Its history of security fixes, above, comes from
  lenient defaults and from formatting values it had not checked.
- **Rust**: `mail-parser` parses whole messages from memory, with no
  dependencies, and decodes many charsets. `mailparse` is smaller and
  keeps raw header bytes beside the decoded values.
- **Apache mime4j** is a streaming (event) parser whose configuration object
  caps line length, header count and content length.
- **MimeKit** (.NET) parses into a tree and keeps sending (MailKit) in a
  separate library.

The common shape: media types and encoded words sit low, beside the HTTP
code that also needs them. Message parsing is its own layer with explicit
limits. Sending lives in a different library. The libraries that set limits
late (Go) or parse leniently by default (Python) are the ones with
denial-of-service and misreading reports.

Revisions of these libraries were not pinned for this note. The claims are
about their documented public APIs, and the ballot should not depend on
anything finer.

## Requirements any option must meet

- **Pure.** Parsing and formatting are functions of bytes and a limits
  value. They have no effects: no `Net`, no `FS`, no credentials, no clock.
- **Bounded.** One limits record caps header bytes, one header line, header
  count, multipart depth, part count, encoded-word output and decoded body
  size. Defaults are finite. Exceeding a cap is a named error, never a
  truncated result.
- **Streaming attachments.** A part body is read through the existing
  stream reader shape, not returned whole, so a large attachment costs
  bounded memory.
- **One scanner per syntax.** Media-type parameters keep using
  `core.net.mime`. Header fields, addresses and multipart framing each get
  one grammar, and HTTP multipart uploads use the same multipart reader as
  mail.
- **Safe formatting.** A formatter refuses CR, LF and NUL in a header value,
  folds long lines, and writes encoded words for non-ASCII text. It never
  writes caller text through unchecked.
- **Errors in two voices.** Like every Core error: a caller sentence, a log
  form, and whether a retry can help (never, for parse errors).

## Options for the ballot

**Question 1: where does mail parsing live?**

- **A. In Core, as `core.mail`** (headers, addresses, multipart, the
  transfer codecs and encoded words), beside `core.net.mime`. Pro: the HTTP
  server can read `multipart/form-data` uploads with the same reader, and
  hostile-input tests run with the Core suite. Con: Core grows by a
  message-format library most programs never call.
- **B. Split: Core gets the shared pieces; a first-party package gets
  messages.** Core gains quoted-printable, RFC 2047 and RFC 2231 decoding and
  a streaming multipart reader, the pieces HTTP needs too. A first-party
  package (working name `mail`) gets RFC 5322 headers, addresses and the
  message tree, and sits beside the sending package of #6826 without
  depending on it. Pro: matches the split in Go and MimeKit, and keeps
  message-level policy out of Core. Con: two places to document, and the
  package needs its own hostile-input cases.
- **C. All in a first-party package.** Core keeps only `core.net.mime`.
  Pro: smallest Core. Con: HTTP uploads would need the package, or a second
  multipart reader in Core, which breaks the one-scanner rule.

This note leans to **B**. It is the only option where HTTP and mail share
one multipart reader and Core does not carry message-level policy.

**Question 2: how are the parsers written?**

- **A. `core.grammar` grammars** for header fields, addresses and
  encoded words, as `core.net.mime` and `core.net.url` already are, with
  hand-written framing for multipart boundaries and transfer decoding
  (byte streams, not token streams).
- **B. Hand-written readers throughout.**

This note leans to **A**. `core.net.mime` and `core.net.url` already parse
their text syntax with grammars, so header fields would follow the same
convention instead of adding a second one.

**Question 3: what is the API shape?**

- **A. A tree.** `parse(bytes, limits) -> Message MailError!`: headers in
  order, a body that is text, bytes, or a list of parts, and attachments as
  stream readers over the source.
- **B. Events.** A pull reader that yields header, part-start, body-chunk
  and part-end events, with a tree built on top for convenience.

This note leans to **B with the tree on top**. The event reader is what makes
attachment streaming and the limits exact. The tree is what most callers
want.

## What the card can close before the ballot

Criterion 3 (one canonical quoted-string scanner for media-type parameters,
with explicit outcomes, used by HTTP and web) does not depend on the ballot
and is implemented in `core.net.mime`. Criterion 2 (hostile-input mail
parsing) waits for the ballot, because its home and API are what the ballot
decides.
