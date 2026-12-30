// Probe of docs/UNCLEAR.md (S65). Run: clang++ -std=c++2c -pedantic-errors expr-new-30-aligned-placement-dealloc.2.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/expr-new-30-aligned-placement-dealloc.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted, no diagnostic, exit 3 (the handler reached)
// g++: accepted, no diagnostic, exit 3
// kijun (S65): undefined: the deallocation function of the exception path has no alignment parameter
// ([new.delete.single]/11), reading (b); reading (a) would make it ill-formed ([expr.new]/30)
#include <new>
struct S { S() { throw 1; } };
int main() { try { new (std::align_val_t(16)) S; } catch (int) { return 3; } return 0; }
