(component
  (core module $guest
    (memory (export "memory") 1)
    (func $normal (export "normal") (result i64) (i64.const 42)))
  (core instance $instance (instantiate $guest))
  (type $result (func (result s64)))
  (func $normal (type $result) (canon lift (core func $instance "normal")))
  (export "normal" (func $normal)))
