// Probe of docs/UNCLEAR.md (S65). Run: clang++ -std=c++2c -pedantic-errors expr-new-30-aligned-placement-dealloc.1.cpp && ./a.out; echo $?
// (and the same with g++); not a kijun program (it replaces global deallocation functions, outside the subset)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted, no diagnostic, output cA16h, exit 3: operator delete(void*, std::align_val_t) called with 16
// g++: accepted, no diagnostic, output cA16h, exit 3
// kijun's reading (b) would call operator delete(void*, std::size_t) (Z), reading (a) makes the program ill-formed
#include <new>
#include <cstdio>
#include <cstdlib>
void operator delete(void* p, std::align_val_t a) noexcept { std::printf("A%d", (int)a); std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::printf("Z"); std::free(p); }
void operator delete(void* p) noexcept { std::printf("U"); std::free(p); }
struct S { S() { std::printf("c"); throw 1; } };
int main() { try { new (std::align_val_t(16)) S; } catch (int) { std::printf("h"); } return 3; }
