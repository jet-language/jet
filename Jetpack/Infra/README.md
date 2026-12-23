# Infrastructure as typed Jet

Describe servers, databases and networks in Jet. The resource types come from
the Terraform and OpenTofu providers, so every service they cover is there. The
plan is a value a test can check, and nothing changes before `apply`.

Write a file with the types you need. It pins the provider by version and hash:

```sh
jet run Jetpack/Infra/Bindings -- hashicorp/aws 5.94.1 aws.jet aws_s3_bucket aws_db_instance
```

Then use it:

```jet
use {
    aws
    infra
}

deployment: fn() -> infra.Plan infra.Problem! {
    logs: aws.S3Bucket{label: "logs", bucket: Val("app-logs")}
    data: aws.DBInstance{label: "data", instance_class: "db.t4g.micro", tags: Val([String:String]{"logs": logs.id()})}
    infra.plan([data, logs])!
}

#Test("the bucket comes first") {
    change: deployment() !! panic("{err.message()}")
    assert_eq(change.steps[0].address, "aws_s3_bucket.logs")
}
```

`logs.id()` is a value the cloud gives out later. It can stand in any text, and
it decides the order. Number and flag fields take `logs.ref("name")` itself.

To make it so, open the provider and apply:

```jet
^providers: [infra.Provider]{infra.open(aws.SOURCE, aws.Provider{region: Val("eu-west-1")})!}
change: infra.preview(infra.plan([data, logs], before)!, ^providers)!
print(change.text())
done: infra.apply(change, ^providers, fn(state: infra.State) { keep_state(state) })
```

- `before` is what the last apply left: `infra.nothing()` the first time, then
  `infra.load(directory, address, key)`.
- `infra.refresh` asks the providers what is really there, so that a change
  made by hand shows in the next plan.
- `infra.preview` asks the providers about the plan without changing anything.
  An update that needs a new resource becomes a replacement and says why.
- `infra.apply` deletes and replaces only with `destroy: true`. It first has
  every step accepted by its provider.

## When an apply fails

`done.problem` says what stopped it and `done.state` what exists now. Keep that
state in both cases: a retry goes on from there and makes nothing twice. The
function given to `apply` gets the state before each create and after each step,
for a program that is stopped half-way.

A resource that was only half made is on record and is replaced next time. If
the provider's answer is lost during a create, nobody knows whether the resource
exists. Every plan then stops with `Problem.Unknown`. Look; if it isn't there,
call `state.forget(address)`.

## State and secrets

`infra.store(directory, state, key)` writes the state as a lock named after the
SHA-256 of its content and returns that name. Sensitive attributes, and other
texts that contain them, are encrypted with `key`; plans and states print them
as `(secret)`. A sensitive field takes a `core.crypto.Secret`.

## Authority

Planning has no effects. Applying needs `Net` and `Secret`. Starting a provider
also needs `Exec`, `Env`, `FS`, `Rand`, `State` and `Time`: it is a program of
its own, downloaded from the OpenTofu registry, checked against the hash in the
generated file and kept in `~/.cache/jet-infra`. It ends with your program.

A `#Test` can check a plan. It can't call `apply`, because a test can't be
given `Secret`; run a program for that, as `tests.jet` does.

## Limits

Plugin protocols 5 and 6 work, on Linux and macOS. Data sources, importing
existing resources, moving a resource to another label and several applies at
once on one state are not there. Steps run one after the other.

`jet run Jetpack/Infra/Fixtures/Live` goes the whole way with two real
providers. It needs the network the first time and costs nothing.
