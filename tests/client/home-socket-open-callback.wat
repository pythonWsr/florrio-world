(module
  (import "observe" "build" (func $build (param i32 i32 i32)))
  (import "observe" "opened" (func $opened (param i32)))
  (func (export "build") (param i32 i32 i32)
    local.get 0
    local.get 1
    local.get 2
    call $build)
  (func (export "opened") (param i32)
    local.get 0
    call $opened))
