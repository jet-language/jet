(component
  (core module $m
    (memory (export "memory") 1)
    (func (export "alloc") (param i32 i32 i32 i32) (result i32) (i32.const 64))
    ;; Both inputs are 38 bytes. Return the same (pointer, length) pair
    ;; pointing directly at the argument, never a separate guest copy.
    (data (i32.const 0) "\40\00\00\00\26\00\00\00")
    (func (export "echo") (param i32 i32) (result i32) (i32.const 0))
    (func (export "poison") (param i32)
      (memory.fill (i32.const 64) (i32.const 88) (i32.const 38)))
    (func (export "fail") (param i32 i32) (result i64) unreachable))
  (core instance $i (instantiate $m))
  (alias core export $i "memory" (core memory $mem))
  (type $echo-t (func (param "text" string) (result string)))
  (type $fail-t (func (param "text" string) (result s64)))
  (func $echo (type $echo-t) (canon lift (core func $i "echo") (memory $mem)
    (realloc (func $i "alloc")) (post-return (func $i "poison"))))
  (func $fail (type $fail-t) (canon lift (core func $i "fail") (memory $mem) (realloc (func $i "alloc"))))
  (export "echo" (func $echo))
  (export "fail" (func $fail)))
