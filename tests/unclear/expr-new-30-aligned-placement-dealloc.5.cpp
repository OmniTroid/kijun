// [expr.new]/29, [expr.delete]/9 (S78): the exception path of new P (no new-extended alignment) and new S (aligned to 32):
// /29 "the normal deallocation function lookup", /9: "If the type is complete ... the function with a parameter of type
// std::size_t is selected".
//   clang++ -std=c++2c -pedantic-errors expr-new-30-aligned-placement-dealloc.5.cpp -o a && ./a
//   g++     -std=c++2c -pedantic-errors expr-new-30-aligned-placement-dealloc.5.cpp -o a && ./a
// Observed (Clang 21.1.8, GCC 16.2.0): both print "new 4", "delete(void*, 4)", "new 32 32", "delete(void*, align 32)", exit 0:
// the sized function for P but the unsized aligned one for S. kijun: operator delete(void*, std::size_t, std::align_val_t) for
// S (not observable: the program replaces the global functions, which the subset does not take).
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
int main() { try { new P; } catch (int) {} try { new S; } catch (int) {} }
