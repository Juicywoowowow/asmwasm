(module
  ;; Recursive fibonacci
  ;; fib(0) = 0, fib(1) = 1, fib(n) = fib(n-1) + fib(n-2)
  (func $fib (export "fib") (param i32) (result i32)
    ;; if n <= 1, return n
    local.get 0
    i32.const 1
    i32.le_s
    if (result i32)
      local.get 0
    else
      ;; fib(n-1) + fib(n-2)
      local.get 0
      i32.const 1
      i32.sub
      call $fib

      local.get 0
      i32.const 2
      i32.sub
      call $fib

      i32.add
    end))
