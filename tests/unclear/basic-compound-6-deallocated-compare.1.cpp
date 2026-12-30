// Probe of docs/UNCLEAR.md (S63). Run: clang++ -std=c++2c -pedantic-errors basic-compound-6-deallocated-compare.1.cpp && ./a.out; echo $? (and the same with g++);
// kijun: build/kijun run tests/unclear/basic-compound-6-deallocated-compare.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0
// g++: accepted; exit 0
// kijun: exit 0 (the comparisons treat p and q as pointers to the object they pointed to)
constexpr bool f() { int* p = new int(1); int* q = p; delete p; return p == q && p != nullptr; }
static_assert(f());
int main() { return f() ? 0 : 1; }
