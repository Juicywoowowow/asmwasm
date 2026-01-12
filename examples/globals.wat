(module
  ;; Global counter (mutable)
  (global $counter (mut i32) (i32.const 0))

  ;; Constant value
  (global $max_value i32 (i32.const 100))

  ;; Get current counter value
  (func (export "get_counter") (result i32)
    (global.get $counter)
  )

  ;; Set counter value
  (func (export "set_counter") (param $value i32)
    (global.set $counter (local.get $value))
  )

  ;; Increment counter and return new value
  (func (export "increment") (result i32)
    (global.set $counter
      (i32.add (global.get $counter) (i32.const 1)))
    (global.get $counter)
  )

  ;; Decrement counter and return new value
  (func (export "decrement") (result i32)
    (global.set $counter
      (i32.sub (global.get $counter) (i32.const 1)))
    (global.get $counter)
  )

  ;; Add to counter and return new value
  (func (export "add_to_counter") (param $n i32) (result i32)
    (global.set $counter
      (i32.add (global.get $counter) (local.get $n)))
    (global.get $counter)
  )

  ;; Get max value (immutable global)
  (func (export "get_max") (result i32)
    (global.get $max_value)
  )

  ;; Check if counter is at max
  (func (export "is_at_max") (result i32)
    (i32.eq (global.get $counter) (global.get $max_value))
  )
)
