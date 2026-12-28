(component
  (core module $calc
    (func $add (export "add") (param $a i64) (param $b i64) (result i64)
      (i64.add (i64.add (local.get $a) (local.get $b)) (i64.const 100))))
  (core instance $guest (instantiate $calc))
  (type $add-t (func (param "a" s64) (param "b" s64) (result s64)))
  (func $add (type $add-t) (canon lift (core func $guest "add")))
  (export "add" (func $add)))
