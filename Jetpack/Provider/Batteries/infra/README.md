# Infrastructure as typed Jet

Describe servers, databases and networks in Jet. The resource types come from
the Terraform and OpenTofu providers, so every service they cover is there. The
steps are a value a test can check, and nothing changes before `apply`.

`infra` comes with Jet. This example makes a random name and an id from it, so it
needs no account and costs nothing. Put these two files in an empty folder.

`bind.jet` writes the types you need from a provider, here to `random.jet`. That
file pins the provider by version and hash:

```jet
use {
    files: core.files
    infra#0.1.0
}

run: fn() (infra.Trouble | IOError)! {
    files.write("random.jet", infra.bindings("hashicorp/random", "3.7.2", ["random_pet", "random_id"])!)!
}
```

`deploy.jet` has the deployment, a test of its plan, and the program that makes it
so:

```jet
use {
    crypto: core.crypto
    process: core.process
    infra#0.1.0
    random
}

deployment: fn() -> [infra.Described] {
    pet: random.Pet{label: "server"}
    [random.ID{label: "bucket", byte_length: 4, prefix: Val("{pet.id()}-")}, pet]
}

#Test("the server comes first") {
    change: infra.compare(deployment()) !! panic(err.message())
    assert_eq(change.steps[0].address, "random_pet.server")
}

run: fn() -[Env, Exec, FS, IO, Net, Rand, Secret, State, Time]> (infra.Problem | infra.Trouble)! {
    key: crypto.Secret.from_text(process.env_nonempty("INFRA_KEY") ?? panic("set INFRA_KEY, the password of the state"))
    before: infra.load("infra-state", key)!
    ^providers: [infra.Provider]{infra.open(random.SOURCE, random.Provider{})!}
    change: infra.plan(deployment(), before, ^providers)!
    print(change.text())
    done: infra.apply(change, ^providers, "infra-state", key)
    loop note in done.notes { print(note) }
    if done.problem == .Val(problem) { return Err(problem.copy()) }
    print(done.state.text())
}
```

```sh
jet run bind.jet
jet test deploy.jet
INFRA_KEY=secret jet run deploy.jet
```

The first `jet run deploy.jet` makes both; the second says `nothing to change`. Run
`bind.jet` again when you need more types.

In a package, `infra: "0.1.0"` goes into the `deps` of `package.jet` and the
programs say only `infra`. Keep `bind.jet` outside it: Jet checks a package as a
whole, so there it couldn't run while a type is missing.

For a cloud only the names change: `infra.bindings("hashicorp/aws", "5.94.1",
["aws_s3_bucket", "aws_db_instance"])`, then `infra.open(aws.SOURCE,
aws.Provider{region: Val("eu-west-1")})`. The first use of a provider downloads
it; AWS has 600 MB and takes some minutes.

- `pet.id()` is a value the provider gives out later. It can stand in any text,
  and it decides the order. Number and flag fields take `pet.ref("name")` itself.
- `ref` takes any path, such as `pet.ref("keepers.team")` or
  `network.ref("rule[0].id")`. `compare` and `plan` refuse a misspelled one and
  name the nearest right one. When a value turns out empty, `plan` or `apply`
  stops before it makes anything from it.
- `before` is what the last apply left in the folder `infra-state`, and empty
  the first time.
- `infra.plan` first asks the providers what is really there, as Terraform does,
  and changes nothing. What someone changed by hand is put back, what they
  deleted is made again:

  ```
  ~ update aws_s3_bucket.logs because of an earlier change or a change from outside
      tags: {"env":"test"} -> {"env":"prod"}
  ```

  An update that needs a new resource becomes a replacement and says why. If one
  resource can't be read there is no plan, only a `Problem`.
- `infra.compare` gives the steps from the record alone, without asking anyone,
  for a test or a first look: `infra.compare(deployment(), before)`. It can't see
  changes made by hand.
- `infra.refresh` is the first half of `plan` on its own: the state as the
  providers find it now. You need it only after an apply that was cut off.
- `infra.apply` deletes and replaces only with `destroy: true`. It first has
  every step accepted by its provider.

What `plan` read is part of the plan, and `apply` saves it. A plan fits only the
state it was made from. If another apply came between, `apply` changes nothing
and says `Problem.Stale`: load the state and plan again. That covers Jet's
own applies, not the cloud: what someone changes there by hand after `plan` is
overwritten, or found by the next `plan`. While one apply is at
work, a second gets `Problem.Busy`.

The provider and its version count as part of a resource. A new version shows
as `another version of hashicorp/aws: 5.94.1 -> 5.95.0` and leaves the resource
in place. Another provider is a replacement: give `plan` and `apply` both, the
old one reads and deletes, the new one makes.

## When an apply fails

`done.problem` says what stopped it and `done.state` what exists now. A retry
goes on from there and makes nothing twice.

The state is written before and after everything a provider does, so this also
holds when the program is killed or the provider's answer is lost. What was
under way then is marked, and every plan stops with `Problem.Unknown`:

- After a change or a delete, `infra.refresh` looks and settles it. One case is
  left to you: no usable answer came to a change, and the resource can't be
  found by its old id. It may have a new one, so look for it, then call `state.forget(address)`.
- What you asked for last counts as done only after a change that ended well.
  After any other end the next plan asks the provider again, also when you go
  back to the old deployment: `~ update … because of an earlier change or a
  change from outside`. `infra.plan` leaves that out where nothing is different.
- A resource that refers to another one is held against what that one really is,
  not what the plan expected of it. When the two differ, `done.notes` says so and
  the next plan has `because of another value of what it refers to`.
- After a create, `state.answer(address)` has what the provider said of the new
  resource, its id included. Look for it and delete it there, then call
  `state.forget(address)`; the next plan makes it again. If the answer is good
  enough to find it, `infra.refresh` does that for you. None says that no answer
  came.

The provider's answer is written, sealed, before Jet compares or shows any of it.
So no answer, however odd, can cost you the id.

A resource that was only half made is on record and is replaced next time.

A provider's answer counts only when it is whole. A missing, empty or broken
one, one of another shape, with parts still unknown, a "gone" after an update or
a "still there" after a delete is an answer that was lost: the resource stays on
record with its mark, and `apply` stops. To a question, such as a plan or a
read, it is `Problem.NoAnswer`, and nothing has changed. A result that differs
from the provider's own plan is recorded and reported, and the next plan mends
it.

## When a provider does something else

Providers built on Terraform's older plugin kit, such as most of AWS, say that
they don't keep to their plans. A value other than the one you asked for doesn't
stop an `apply` there, but you see it:

```
done.notes         aws_db_instance.data: the provider has another value than
                   asked for in engine_version; it may be the same in another
                   notation
done.state.text()  aws_db_instance.data (not as asked: engine_version)
the next plan      ~ update aws_db_instance.data because of another value than
                   asked for in engine_version
```

Only the attribute is named, never the value. The next `apply` tries once more.
If the provider ends at the same value again, or `infra.plan` finds that it
sees no difference, you aren't told again: there is no update and no note. The
plan and the state still say so in a few words:

```
nothing to change, still not as asked: aws_db_instance.data (engine_version)
```

It is news again when you ask for something else or the value changes. Writing
the value the provider's way in the deployment ends it.

A missing key, null, an empty text, `false` and `0` are five different values, `1`
isn't `"1"`, and `a` isn't `A`. Only these are the same:

- numbers with the same value: `1`, `1.0` and `10e-1`, compared digit by digit
- a set in another order, and the keys of a map in another order
- from a provider that doesn't keep to its plans: JSON in a text, laid out anew,
  and a last line break

Where you left something out, the provider's plan counts instead, and what it
computes is free.

## State and secrets

The folder holds a lock for each apply, named after the SHA-256 of its content,
and the file `current` with the name of the newest. Everything is sealed with
`key`: a lock that was changed or cut off, or that has another key, is refused.
Sensitive attributes are encrypted, and so is every other text, number or map
that contains a secret of the deployment: one of the provider's, one of another
resource, as it is or in base64, hexadecimal or with escapes. The state prints
them as `(secret)`. A sensitive field takes a `core.crypto.Secret`.

This holds for a secret of any length. A password of one or two letters is in
many harmless texts too, and all of those are sealed: `value` gives None for
them, and messages of the provider can be left out. A longer password avoids
that. A secret you also write as ordinary text is ordinary text in the plan; in
the state it is sealed. Yes and no can't be recognized in other texts.

What a provider says is shown only after every secret of the deployment was cut
out of it. Its message is left out as a whole when it holds one in another form,
such as base64, or a piece of one with 24 letters or more. Two secrets Jet can't recognize: one the
provider took from the environment itself, and one that a provider scrambles in
its own way.

A state can have 64 MiB. A larger one isn't saved: `apply` stops, and the last
state stays with the mark of what was under way.

Two things the folder can't notice. If someone puts back an older `current`
with its lock, that is a valid state, only an old one: `plan` then sees what was
changed since, but not what was made since. And only programs on one machine see
each other's applies: a folder that is copied or synced between machines needs a
lock of its own.

## Authority

`compare` has no effects. `plan` needs `Net`, `Secret` and `Time.Wait` to talk
to the providers; `apply` also `FS`, `Env` and `Rand` for the state. Starting a
provider also needs `Exec`, `Env`, `FS`, `Rand`, `State` and `Time`: it is a program of
its own, downloaded from the OpenTofu registry, checked against the hash in the
generated file and kept in `~/.cache/jet-infra`. It ends with your program.

A `#Test` can check what `compare` gives. It can't call `plan` or `apply`,
because a test can't be given `Secret`; run a program for that, as `tests.jet`
does.

## Limits

Plugin protocols 5 and 6 work, on Linux and macOS. Data sources, importing
existing resources, moving a resource to another label and several applies at
once on one state are not there. Steps run one after the other.

In Jet's own source, `jet run Jetpack/Provider/Batteries/infra/Fixtures/Live`
goes the whole way with two real providers. It needs the network the first time and costs nothing.
