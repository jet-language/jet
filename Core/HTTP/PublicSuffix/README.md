# Public Suffix List snapshot

`core.http.client`'s cookie jar uses the Public Suffix List to find a
host's registrable domain (its site) and to reject a cookie `Domain` that is
a public suffix.

- Source: https://publicsuffix.org/list/public_suffix_list.dat
- Retrieved: 2026-07-21
- License: Mozilla Public License 2.0 (https://www.mozilla.org/MPL/2.0/)
- Upstream SHA-256: `bc29842a9ffd0b804db0094ba649d2365224f6b65cd415271dc90fa6005f2856`
- Canonicalizer: Python 3.14.6 standard-library `idna` codec (IDNA 2003)
- Compact SHA-256: `1f47883b1e6a9a502f93fbe054437e69eb088933a94b416a1d89f973da242811`

`public_suffix_list.dat` keeps every upstream rule that is not a comment or a
blank line, in source order. Each label is converted with IDNA ToASCII and
lowercased. The `*.` and `!` rule markers stay as they are. One ASCII space
separates the rules, and one newline ends the file. Matching therefore stays
entirely ASCII: a Unicode rule such as `公司.cn` covers its URL-host form
`xn--55qx5d.cn`.

`Core/HTTP/Client.jet` embeds the file with `embed_file` when the compiler
builds. The installed toolchain carries it, and Jet programs never read it
at runtime.

To update the snapshot:

1. Download the source and check its license and upstream hash.
2. Apply the stated canonicalizer to each label.
3. Remove comments and blank lines, and join the rules with one space.
4. Refresh the retrieval date, the canonicalizer version and both hashes.
5. Run the `HTTPClientLaw` cookie cases.
