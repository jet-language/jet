(component
  (core module $m
    (func (export "ping") (result i64)
      (i64.const 7)))
  (core instance $i (instantiate $m))
  (type $plain (func (result s64)))
  (func $ping (type $plain) (canon lift (core func $i "ping")))
  (export "ping" (func $ping)))
