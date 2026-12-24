# API review checklist

Every new or changed public API in Core or a Jetpack package answers the eight
questions below before it lands. They apply
[pillar 9](../philosophy.md#philosophy-pillars): every domain ships a strong
layer of composable primitives, and Pareto wrappers sit on top of those public
primitives for the common work.
[Law 9](../stdlib-api-laws.md#law-9--composable-primitives-first-pareto-wrappers-on-top)
of the Core API laws states the rule; this page is how a reviewer checks it.
Record the eight answers in the API's
[review record](../stdlib-api-laws.md#review-record), using the shared terms in
[the vocabulary](../vocabulary.md).

## The eight questions

1. **Primitive.** Which public, documented function is the primitive for
   this job, and can it express every variant the domain needs? Name it.
2. **Wrapper.** Is this API the primitive or a wrapper? A wrapper calls only
   public primitives; it never reaches a private worker that its callers
   cannot reach.
3. **Variants.** Are variants that share a result and safety shape typed,
   defaulted options on one function, written after `*`, rather than sibling
   names? Name the sibling that remains and the difference in parameters,
   result, fallibility, or safety that keeps it.
4. **Typed options.** Is each option a case of an enum or a domain type,
   with no `Bool` flag or text naming a policy?
5. **Positional list.** Are only the required values positional, at most
   four of them, with no positional `Bool`?
6. **Variadics.** Where callers pass a run of values written in place, does
   the API take a variadic parameter instead of a list literal?
7. **Defaults.** Does the bare call do the safest common thing, with every
   default written in the signature where a reader sees it?
8. **One layer down.** When a caller outgrows the wrapper, can they move to
   the primitive with the same types and without a rewrite, and does an
   example under `Examples/` show both?

## The `api` lint group

`jet lint --api <file>` checks the mechanical rules and exits 1 when it finds
one. Each is a `.Report` lint, so `jet lint <file>` lists it too:

| Code | Lint name | What it reports | Question |
| --- | --- | --- | --- |
| L2402 | `constant_sibling` | A public function whose whole body passes a private worker its own parameters and constants. | 1, 2, 3 |
| L2403 | `long_positional_list` | More than four required positional parameters. | 5 |
| L2405 | `string_policy` | A text parameter the body compares with two or more texts written in place. The only required parameter is the text the function reads, so it is not judged. | 4 |
| L2406 | `list_literal_param` | A list as the last positional parameter that every call in the file writes in place. Bytes, methods and functions the file never calls are not judged. | 6 |
| L2407 | `identical_twin` | A function with the parameters, result and body of one beside it, or one that only forwards its parameters to another public function. | 3 |
| L2408 | `copy_setter` | A function that copies a value, sets fields of the copy to its parameters or constants, and returns it. | 3, 7 |

The rules live in one place,
[`APILints.jet`](../../../Compiler/JetFoundation/Source/Policy/APILints.jet),
and judge a library's public API: an entry file, a dedicated test file and a
private part of a Core module (a row of
[`CoreSourceParts.tsv`](../../../Compiler/Prelude/CoreSourceParts.tsv), which
no program can import) are not judged. The guard
[`Tests/Guards/CompilerGuards/APILints`](../../../Tests/Guards/CompilerGuards/APILints/api_lints.jet) runs
the same rules over Core and Jetpack and holds each file to the ceiling in
its [ledger](../../../Tests/Guards/CompilerGuards/APILints/ceilings.tsv); `jet test Tests/Guards/CompilerGuards --filter api_lints`
runs it. A ceiling only
falls: when a file earns fewer findings, lower its row to match; a file
without a row earns none.

The lints cannot settle questions 7 and 8, and answer question 6 only for
calls in the same file. The reviewer answers those from
the call sites and the example.
