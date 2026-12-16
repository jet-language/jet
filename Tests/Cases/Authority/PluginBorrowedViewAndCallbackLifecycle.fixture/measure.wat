(component
  (core module $memory-module
    (memory (export "memory") 1)
    (global $heap (mut i32) (i32.const 4096))
    (func $realloc (export "cabi_realloc") (param $ptr i32) (param $old i32) (param $align i32) (param $new i32) (result i32)
      (local $at i32)
      (local $pages i32)
      (local.set $at (global.get $heap))
      (global.set $heap (i32.add (local.get $at) (local.get $new)))
      (local.set $pages (i32.shr_u (i32.add (global.get $heap) (i32.const 65535)) (i32.const 16)))
      (if (i32.gt_u (local.get $pages) (memory.size))
        (then (drop (memory.grow (i32.sub (local.get $pages) (memory.size))))))
      (local.get $at)))
  (core instance $memory-instance (instantiate $memory-module))
  (alias core export $memory-instance "memory" (core memory $memory))
  (core module $measure
    (import "host" "memory" (memory 1))
    (func $measure (export "measure") (param $ptr i32) (param $len i32) (result i64)
      (i64.extend_i32_u (local.get $len))))
  (core instance $guest (instantiate $measure
    (with "host" (instance
      (export "memory" (memory $memory))))))
  (type $measure-t (func (param "text" string) (result s64)))
  (func $measure (type $measure-t) (canon lift (core func $guest "measure") (memory $memory) (realloc (func $memory-instance "cabi_realloc"))))
  (export "measure" (func $measure)))
