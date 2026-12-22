# Typed infrastructure

The first binding covers creates for Terraform's `hashicorp/null` provider.
A `Resource` names one `null_resource` and its integer revision trigger.
Use a lower-case Jet identifier as its local name. Planning takes no effects.

```jet
use infra

deployment: fn() -[]> infra.Plan infra.Problem! {
    infra.plan([infra.Resource]{
        infra.Resource{name: "db", revision: 2},
        infra.Resource{name: "app", revision: 1},
    })
}
```

Pass the plan, a configured provider and a `core.crypto.Secret` to
`infra.apply` under `Net` and `Secret`. The provider boundary models the
[tfplugin6 ApplyResourceChange request](https://github.com/hashicorp/terraform-plugin-go/blob/main/tfprotov6/internal/tfplugin6/tfplugin6.proto)
for a creation. The adapter owns the connection, planned state and private
data. The included fake checks the JSON configuration locally. This package
does not start a plugin or supply a live gRPC transport.

Save the returned state with `infra.store(directory, state)` in an existing
directory. Keep the returned SHA-256 address. On the next run pass
`infra.load(directory, address)` as the prior state to `infra.plan`.
Locks contain only the provider identity, resource names, revisions and
numeric IDs. Keep credentials out of names. A missing desired resource stays
in the lock. Changing a revision requires replacement and fails before any
provider call. Provider calls are sequential. After a partial provider failure
reconcile the provider before retrying, as a failed apply cannot undo a create.
