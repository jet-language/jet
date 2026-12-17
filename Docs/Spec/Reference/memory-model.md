# Memory model: expert memory gates (S58)

The [expert memory tier](../spec.md#expert-memory-tier) uses one rule: **does
using the item rely on the caller to prove the liveness, alignment, extent or
ownership of raw storage?** If so, the operation requires both `use core.mem`
and a `Raw` duty, discharged at an audited `#Raw("reason")` boundary. Otherwise
the import suffices. In particular, an owning allocator checks its own storage;
a raw dereference does not. Taking an inert address does not grant permission to
read it or extend the allocation's lifetime.

| Gate | Items |
| --- | --- |
| Import: owners and allocation | `Arena`, `Bump`, `Pool`, `Fixed`, `Allocator`, `AllocError`, `Region`, `Block` |
| Import: checked places and inert values | `Ptr`, `Pin`, `pin`, `address_of`, `CSize`, `stream_store` |
| Audit: pointer construction and positioning | `from_addr`, `Ptr.from_addr`, `Ptr.cast`, `Ptr.add`, `Ptr.offset`, `Ptr.byte_offset`, `alloc_raw` |
| Audit: access through a pointer | `window`, `volatile_read`, `volatile_write`, `copy`, `fill`, `list_append`, `list_copy` |
| Audit: release, transfer and accounting | `free_raw`, `Region.adopt`, `mapped`, `unmapping` |
| Ambient exceptions | The Prelude exposes the lock-free state holder `Atomic` and the checked-place operations `swap` and `replace`. |

Members inherit their type's gate unless listed separately. The same audit rule
covers raw address formation `*x` and dereference `p.*`. The executable table is
`CORE_MEM_GATE_TIERS` in `Compiler/JetFoundation/Data/Syntax/CoreSurface.jet`.
Reserved implementation helpers and the separately admitted `core.mem.native`
provider module are not public `core.mem` exports.
