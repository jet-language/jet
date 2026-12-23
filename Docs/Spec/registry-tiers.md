# Registry tiers

This page defines the trust and publish gates for Core and Community registry
packages. It covers receipts, names, signatures, maintainer liveness, and user
projections. The executable publish/index paths are
`Jetpack/Publication/Source/Tier.jet`, `Jetpack/Publication/Source/NamePolicy.jet`,
`Jetpack/Publication/Source/Index.jet`, `Jetpack/Publication/Source/Policy.jet`,
and `Compiler/JetCLI/Source/CLI/Publish.jet`.

## Core tier

The Core tier contains packages reviewed by a registry maintainer. The receipt
is committed outside the package source tree at:

```text
reviews/<package>/<version>.review
```

It has this exact form:

```text
jet-registry-core-review-v1
package=<package>
version=<version>
reviewer=<maintainer-id>
decision=approved
```

`jet registry publish` refuses a Core release when the receipt is missing,
malformed, names a different package or version, has an empty reviewer, or does
not say `decision=approved`. `Tier.jet::publication_require_core_review`
reads and validates this file before the index can be changed.

## Community tier

`JET_REGISTRY_TIER=community` selects the Community channel; an invalid or
missing value defaults to Core. Community is open only when all five machine
gates pass:

- **#935 live signature chain** verifies the candidate and its index chain;
- **#431 advisory audit** uses a signed local feed, pinned trust root, freshness
  policy, and no advisory or maturity matches;
- **#1912 package-name policy** passes the confusable, suffix, and distance
  checks;
- **#1913 maintainer liveness** passes the required liveness status;
- **doc examples** passes: every `///` example of the package runs and passes
  (see below).

The immutable index records `tier` and a semicolon-delimited `gate_status` for
each version, with the fields `signature`, `audit`, `name`, `liveness`,
`review`, `examples`, and `example_coverage`. Community acceptance requires the
five Community gate fields to be `passed`; `review` is `not-required` for
Community. A blocked gate stops the publish before artifact or index mutation.
The gate computation is in `Policy.jet::publication_community_gate_status`,
and the publish ordering is in `Compiler/JetCLI/Source/CLI/Publish.jet`.

D-REGCURATE1=C is the owner-ratified Community trust model. The gate is
fail-closed: a missing required feed, key, name result, or liveness result is
not a pass. The Core review receipt remains required for Core publications and
for signing-key takeovers.

## Doc examples and coverage

Every tier runs the package's doc examples before publication: when the
package has any `///` example, `jet registry publish` runs `jet test --docs`
on the entry, and a failing example refuses the publish with `E2614` before
the tests run and before any registry mutation; `--force` does not bypass it.
No public function is exempt from this run. The publish log prints the
example count and the coverage, the number of public functions (methods
included, as `Owner.method`) that have at least one passing example out of all
public functions, and the index records the coverage as
`example_coverage=<covered>/<public>` beside `examples=passed`. `jet inspect
info` shows it as `Example coverage: <covered> of <public> public functions`.

## Version class

`jet registry publish` holds each release to the public API snapshot of the
highest published version below it and classifies the change from the API and
effect rows: a removed or changed item, a widened effect row or cap, or a
removed `!Mem.*` denial or raised denial bound, is a major change; an added
item, a narrowed effect row or cap, or an added denial or lowered bound, is a
minor change; no row change is a patch. A version below the smallest release of that
class refuses: `E1218` for a major change and `E2612` for a minor change, each
naming the smallest release that covers it (the next major release, or the
next minor release below 1.0 for a breaking change; the next minor release for
an added item). `--force` publishes anyway with a warning banner.

## Trusted publishing

A registry may bind a package to one CI workflow, so only that workflow can
publish it and no stored publish token exists. The binding is the registry
file `trusted-publishers/<package>`:

```text
jet-registry-trusted-publisher-v1
issuer=https://token.actions.githubusercontent.com
repository=<owner>/<repo>
workflow=<workflow file name>
```

The issuer's keys are pinned as a JWKS at `oidc-issuers/<issuer host>.jwks`:
its Ed25519 keys (`kty` `OKP`, `crv` `Ed25519`, tokens signed EdDSA) and its
RSA signing keys of 2048 to 8192 bits (tokens signed RS256, as GitHub and
GitLab sign). Other keys in the file are skipped. The kind of the pinned key
decides how a token is checked, never the token.

In CI, publishing needs no secret and no extra setting:

```yaml
# .github/workflows/release.yml
permissions:
  id-token: write
steps:
  - run: jet registry publish
```

On GitHub Actions, `jet registry publish` asks for the job's own identity
token when the registry binds the package to a workflow. Any other CI passes
its token in `JET_REGISTRY_ID_TOKEN`; on GitLab:

```yaml
release:
  id_tokens:
    JET_REGISTRY_ID_TOKEN:
      aud: jet-registry:jet
  script: jet registry publish
```

The token's audience is `jet-registry:<registry name>`. Before any key, clone,
or mutation, a token from the environment that is not a signed identity token
(an opaque stored token), has no `exp` or `iat`, or lives longer than an hour
is refused with `E2613`. After the registry checkout, a bound package needs a
token whose signature verifies with a pinned key and whose issuer, audience,
validity window, repository and workflow match the binding; anything else, a
missing token, or a CI token for an unbound package is `E2615`. GitHub tokens
name the job with `repository`, `workflow_ref`, and `sha`; GitLab tokens with
`project_path`, `ci_config_ref_uri`, and `sha`. The verified identity is
recorded in the index entry as
`publisher=issuer=..;repository=..;workflow=..;commit=..`, so the
transparency-log record of the release names the repository, workflow, and
commit that published it.

### Publishing from your own machine

`jet registry login` proves who you are for at most an hour:

```text
$ jet registry login
Log in to registry `jet`:
  1. Open https://login.example.com/device
  2. Enter the code WDJB-MJHT
Waiting for you ...
Logged in as ada@example.com. `jet registry publish` works for the next 59 minutes.
$ jet registry publish
```

A registry offers it with one file, `login`, and the issuer's pinned keys:

```text
jet-registry-login-v1
issuer=https://login.example.com
client_id=<the client Jet is at the issuer>
device_endpoint=https://login.example.com/device
token_endpoint=https://login.example.com/token
```

The issuer is any OpenID provider whose public clients may use the device flow
(RFC 8628). The endpoints are https; `http://127.0.0.1:<port>` also works, for
a test on one machine. Jet keeps only the identity token, readable by you
alone, beside your signing key as `<registry>.login`; it asks for no access or
refresh token, and an issuer whose identity tokens live longer than an hour is
refused with `E2613`.

A registry with a `login` file takes no release without an identity. A
package's binding says which users may publish it, beside its workflow or
instead of it:

```text
jet-registry-trusted-publisher-v1
user=ada@example.com
user=bob@example.com
```

A user is the email address the issuer says it verified, else the issuer's id
for them (`sub`). A package without a binding takes any logged-in user, and
its pinned signing key still decides who may publish the next version. The
index entry records `publisher=issuer=..;user=..`, which is public.

The checks live in `Jetpack/Publication/Source/Registry/TrustedPublisher.jet`
and `DeviceLogin.jet`, the command in
`Compiler/JetCLI/Source/CLI/RegistryLogin.jet`.

Limits of this release: issuer keys are pinned registry files, not fetched;
`jet registry yank` asks for no identity; and in a serverless Git registry the
check runs in the publishing client, so the registry's push policy must also
enforce it.

## Package-name policy (#1912)

### Mechanical checks

At publish time, Jet compares the candidate with every existing index name.
`NamePolicy.jet` first builds a case-folded confusable skeleton
for selected Latin, Greek, Cyrillic, and diacritic lookalikes, then computes
Levenshtein distance on that skeleton. The policy reserves names ending in:

- `-fixed`
- `-patched`
- `-bin`

An exact confusable match or reserved suffix blocks publish. Edit distance 1
blocks publish. Edit distance 2 emits `L2608` and allows the publish. A blocked
name emits `E2608`; `--force` does not bypass this policy.

### Ratified thresholds (D-1912-NAME1=A)

The same policy applies to Core and Community at publish time:

- `block=1`: block a candidate at distance 1 from an existing name;
- `warn=2`: warn at distance 2 and allow the publish;
- block confusable and homoglyph matches;
- block the three reserved suffixes;
- do not let `--force` bypass the result.

These thresholds are owner-ratified policy, not a suggestion to resolve a name
against only the candidate package's own index file.

## Maintainer liveness and takeover (#1913)

### Rights-first liveness policy

D-1913-LIVENESS1=C is owner-ratified with no forced reclaim:

- mark a package dormant after 365 days without a signed release or response;
- make three contact attempts and give 90 days' notice;
- allow three independent registry maintainers to approve a voluntary transfer
  only;
- never reclaim a package against an active maintainer objection;
- if a transfer fails, require the new maintainer to publish under a new name.

The package record exposes `liveness` as one of the required Community gate
fields. The policy's dormancy clock and contact process are not inferred from a
stale package name or silently converted into ownership; the registry must
carry an explicit passing liveness result before Community can open.

### Enforced signing-key takeover

A non-empty `public_key` different from the first non-empty key pinned for a
package is a maintainer takeover, not an ordinary rotation. The new key must
sign `content_hash`, and
`reviews/<package>/<version>.review` must contain the approved receipt above.
`Index.jet::publication_validate_takeover` enforces both requirements before
an immutable index line is written; fetch verification applies the same
signature and tier checks. A normal later release leaves `public_key` empty and
uses the pinned key.

A takeover review does not authorize forced reclaim or override an active
maintainer objection. The old warning-only key-rotation path is not a valid
substitute for the review receipt.

## User-visible projections

Registry resolution writes `tier` and `gate-status` into the lock. `jet fetch`
and `jet update` print the tier and gate status for every Jet registry package,
and `jet inspect info` prints the same fields, the maintainer liveness, and the
example coverage from the package record. JSON discovery carries `tier` and
`gate_status`; package hovers display the tier and the maintainer-liveness
value from that local record. The lock projection is implemented in the
package-resolution path, and the discovery projection is in
`Jetpack/CLI/Source/Commands/DiscoveryCommands.jet`.
