// [expr.new]/20, /29 (S78, CWG2812): new (std::align_val_t(64)) S for S aligned to 32: /20 selects operator new(std::size_t,
// std::align_val_t) with 64 by its second argument list; the constructor throws.
//   clang++ -std=c++2c -pedantic-errors expr-new-30-aligned-placement-dealloc.4.cpp -o a && ./a
//   g++     -std=c++2c -pedantic-errors expr-new-30-aligned-placement-dealloc.4.cpp -o a && ./a
// Observed (Clang 21.1.8, GCC 16.2.0): both print "new 32 64" then "delete(void*, align 64)", exit 0: the deallocation
// function passed the new-placement's alignment. kijun (reading (b)): [expr.delete]/9 for S passes 32, so undefined
// ([new.delete.single]/11; tests/run/ub-new-extended-alignment-exception-path.cpp).
#include <new>
#include <cstdio>
#include <cstdlib>
void* operator new(std::size_t n) { std::printf("new %zu\n", n); return std::malloc(n); }
void* operator new(std::size_t n, std::align_val_t a) { std::printf("new %zu %zu\n", n, (std::size_t)a); return std::aligned_alloc((std::size_t)a, 64); }
void operator delete(void* p) noexcept { std::puts("delete(void*)"); std::free(p); }
void operator delete(void* p, std::size_t n) noexcept { std::printf("delete(void*, %zu)\n", n); std::free(p); }
void operator delete(void* p, std::align_val_t a) noexcept { std::printf("delete(void*, align %zu)\n", (std::size_t)a); std::free(p); }
void operator delete(void* p, std::size_t n, std::align_val_t a) noexcept { std::printf("delete(void*, %zu, align %zu)\n", n, (std::size_t)a); std::free(p); }
struct P { int v; P() { throw 1; } };
struct alignas(32) S { int v; S() { throw 2; } };
int main() { try { new (std::align_val_t(64)) S; } catch (int) {} }
