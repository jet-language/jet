;; One export, `ping`, which returns 7.
(component
  (core module $m
    (memory (export "memory") 1)
    (func $ping (export "ping") (result i64)
      (i64.const 7)))
  (core instance $i (instantiate $m))
  (type $t (func (result s64)))
  (func $ping (type $t)
    (canon lift (core func $i "ping")))
  (export "ping" (func $ping)))
