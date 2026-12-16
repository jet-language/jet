(component
  (core module $calc
    (func $add (export "add") (param $a i64) (param $b i64) (result i64)
      (i64.add (local.get $a) (local.get $b)))
    (func $fail (export "fail") (result i64)
      unreachable))
  (core instance $guest (instantiate $calc))
  (type $add-t (func (param "a" s64) (param "b" s64) (result s64)))
  (type $fail-t (func (result s64)))
  (func $add (type $add-t) (canon lift (core func $guest "add")))
  (func $fail (type $fail-t) (canon lift (core func $guest "fail")))
  (export "add" (func $add))
  (export "fail" (func $fail)))
