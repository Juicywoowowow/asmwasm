(module
  ;; Iterative factorial using a loop
  (func (export "factorial") (param $n i32) (result i32)
    (local $result i32)

    ;; result = 1
    (local.set $result (i32.const 1))

    ;; while (n > 1) { result *= n; n--; }
    (block $done
      (loop $loop
        ;; if n <= 1, exit loop
        (br_if $done (i32.le_s (local.get $n) (i32.const 1)))

        ;; result = result * n
        (local.set $result
          (i32.mul (local.get $result) (local.get $n)))

        ;; n = n - 1
        (local.set $n
          (i32.sub (local.get $n) (i32.const 1)))

        ;; continue loop
        (br $loop)
      )
    )

    ;; return result
    (local.get $result)
  )

  ;; Recursive factorial
  (func (export "factorial_recursive") (param $n i32) (result i32)
    ;; if n <= 1 return 1
    (if (result i32) (i32.le_s (local.get $n) (i32.const 1))
      (then (i32.const 1))
      (else
        ;; return n * factorial(n - 1)
        (i32.mul
          (local.get $n)
          (call $factorial_recursive
            (i32.sub (local.get $n) (i32.const 1)))
        )
      )
    )
  )

  ;; Helper function referenced by name
  (func $factorial_recursive (param $n i32) (result i32)
    (if (result i32) (i32.le_s (local.get $n) (i32.const 1))
      (then (i32.const 1))
      (else
        (i32.mul
          (local.get $n)
          (call $factorial_recursive
            (i32.sub (local.get $n) (i32.const 1)))
        )
      )
    )
  )
)
