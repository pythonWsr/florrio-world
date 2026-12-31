(module
  (import "observe" "complete" (func $complete (param i32 i32)))
  (func (export "complete") (param i32 i32)
    local.get 0
    local.get 1
    call $complete))
