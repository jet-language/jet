(component
  (core module $memory
    (memory 1)
    (func (export "probe") (param i64) (result i64)
      (i64.store offset=8 (i32.wrap_i64 (local.get 0)) (i64.const 42))
      (i64.load (i32.add (i32.wrap_i64 (local.get 0)) (i32.const 8)))))
  (core instance $guest (instantiate $memory))
  (type $op (func (param "base" s64) (result s64)))
  (func $probe (type $op) (canon lift (core func $guest "probe")))
  (export "probe" (func $probe)))
