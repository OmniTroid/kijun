// [expr.delete]/8, /9, /10, [class.dtor]/15 (S78): "If the type has new-extended alignment": for a delete through a class with a
// virtual destructor whose dynamic type has new-extended alignment (here B has none, D 32; and B 32, E 64).
//   clang++ -std=c++2c -pedantic-errors expr-delete-9-new-extended-type.1.cpp -o a && ./a
//   g++     -std=c++2c -pedantic-errors expr-delete-9-new-extended-type.1.cpp -o a && ./a
// Observed (Clang 21.1.8, GCC 16.2.0): both print
//   new 32 32 / delete 32 32 / new 64 64 / delete 64 64
// (the dynamic type's alignment, the sized aligned function), exit 0. kijun: the selection at the dynamic type's virtual
// destructor (Program.vdeallocs), the same functions; its run form tests/run/new-extended-alignment-virtual-destructor.cpp.
#include <new>
#include <cstdio>
#include <cstdlib>
void* operator new(std::size_t n, std::align_val_t a) { std::printf("new %zu %zu\n", n, (std::size_t)a); return std::aligned_alloc((std::size_t)a, 64); }
void operator delete(void* p, std::size_t n, std::align_val_t a) noexcept { std::printf("delete %zu %zu\n", n, (std::size_t)a); std::free(p); }
void operator delete(void* p, std::align_val_t a) noexcept { std::printf("delete - %zu\n", (std::size_t)a); std::free(p); }
struct B { virtual ~B() {} };
struct alignas(32) D : B { };
struct alignas(32) C { virtual ~C() {} };
struct alignas(64) E : C { };
int main() { B* pb = new D; delete pb; C* pc = new E; delete pc; }
