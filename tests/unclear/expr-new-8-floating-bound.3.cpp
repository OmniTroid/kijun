// Probe of docs/UNCLEAR.md (S64). Run: clang++ -std=c++2c -pedantic-errors expr-new-8-floating-bound.3.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/expr-new-8-floating-bound.3.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted; the binary throws std::bad_alloc, uncaught: terminate, exit 134
// g++: rejected, error: expression in new-declarator must have integral or enumeration type
// kijun (S65): ill-formed (a constant bound with an invalid value, reading (a))
int main() { int* p = new int[1e30]; delete[] p; return 0; }
