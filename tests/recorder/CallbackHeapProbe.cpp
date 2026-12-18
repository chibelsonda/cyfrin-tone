#include <cstddef>
#include <new>

namespace
{
// Sampling the counter around processBlock excludes the writer, GUI and decoder threads.
// GNU ld can only wrap references from objects linked into the test executable.
thread_local unsigned calls = 0;
}

/// Return the calling thread's cumulative allocation and deallocation call count.
unsigned callbackHeapCalls() noexcept { return calls; }

extern "C"
{
void* __real_malloc(std::size_t);
void* __real_calloc(std::size_t, std::size_t);
void* __real_realloc(void*, std::size_t);
void __real_free(void*);
void* __real__Znwm(std::size_t);
void* __real__Znam(std::size_t);
void* __real__ZnwmRKSt9nothrow_t(std::size_t, const std::nothrow_t&);
void* __real__ZnamRKSt9nothrow_t(std::size_t, const std::nothrow_t&);
void __real__ZdlPv(void*);
void __real__ZdaPv(void*);
void __real__ZdlPvm(void*, std::size_t);
void __real__ZdaPvm(void*, std::size_t);

// Forward unmodified arguments so allocation failure and normal C++ exceptions are preserved.
void* __wrap_malloc(std::size_t n) { ++calls; return __real_malloc(n); }
void* __wrap_calloc(std::size_t n, std::size_t bytes) { ++calls; return __real_calloc(n, bytes); }
void* __wrap_realloc(void* p, std::size_t n) { ++calls; return __real_realloc(p, n); }
// A borrowed JUCE buffer destroys an empty HeapBlock. free(nullptr) releases no storage.
void __wrap_free(void* p) { if (p != nullptr) ++calls; __real_free(p); }
void* __wrap__Znwm(std::size_t n) { ++calls; return __real__Znwm(n); }
void* __wrap__Znam(std::size_t n) { ++calls; return __real__Znam(n); }
void* __wrap__ZnwmRKSt9nothrow_t(std::size_t n, const std::nothrow_t& tag)
{
    ++calls;
    return __real__ZnwmRKSt9nothrow_t(n, tag);
}
void* __wrap__ZnamRKSt9nothrow_t(std::size_t n, const std::nothrow_t& tag)
{
    ++calls;
    return __real__ZnamRKSt9nothrow_t(n, tag);
}
void __wrap__ZdlPv(void* p) { ++calls; __real__ZdlPv(p); }
void __wrap__ZdaPv(void* p) { ++calls; __real__ZdaPv(p); }
void __wrap__ZdlPvm(void* p, std::size_t n) { ++calls; __real__ZdlPvm(p, n); }
void __wrap__ZdaPvm(void* p, std::size_t n) { ++calls; __real__ZdaPvm(p, n); }
}
