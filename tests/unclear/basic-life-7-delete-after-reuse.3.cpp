// Probe of docs/UNCLEAR.md (S75). Run: clang++ -std=c++2c -pedantic-errors basic-life-7-delete-after-reuse.3.cpp && ./a.out; echo $? (and the same with g++);
// kijun: build/kijun run tests/unclear/basic-life-7-delete-after-reuse.3.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0; -fsanitize=address,undefined: no report
// g++: accepted; exit 0; -fsanitize=address,undefined: no report
// kijun: exit 0
#include <new>
int main() {
  unsigned char* b = new unsigned char[sizeof(int)];
  int* p = static_cast<int*>(operator new(sizeof(int), b));
  *p = 3;
  int r = *p;
  delete[] b;
  return r - 3;
}
