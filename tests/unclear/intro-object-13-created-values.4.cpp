// Probe of docs/UNCLEAR.md (S76). Run: clang++ -std=c++2c -pedantic-errors intro-object-13-created-values.4.cpp && ./a.out; echo $? (and the same with g++; also -O2 and -fsanitize=address,undefined through asan-run);
// kijun: build/kijun run tests/unclear/intro-object-13-created-values.4.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31 (diagnostics' line numbers count without these six header lines):
// clang++: accepted (libstdc++ 16's <memory>); exit 0 (-O0 and -O2; the sanitizers report nothing): [obj.lifetime]/5's value, x's object representation (1.0f)
// g++: accepted; exit 0 (the same)
// kijun: not in the subset (std::start_lifetime_as and <memory> are not in the implementation's headers)
#include <memory>
int main() { int x = 0x3f800000; float* f = std::start_lifetime_as<float>(&x); return *f == 1.0f ? 0 : 1; }
