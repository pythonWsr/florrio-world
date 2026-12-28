// Emscripten's libc++ exposes this weak, overridable termination hook for
// diagnostics that cannot throw because the candidate is built with
// -fno-exceptions.  The default hook formats an error through stdio, which
// would add WASI fd_* imports to a standalone module.  A Wasm trap is the
// correct terminal behavior for this no-return boundary and keeps the host
// ABI closed.
#include <__config>

_LIBCPP_BEGIN_NAMESPACE_STD

[[noreturn]] void __libcpp_verbose_abort(const char*, ...) noexcept {
  __builtin_trap();
}

_LIBCPP_END_NAMESPACE_STD
