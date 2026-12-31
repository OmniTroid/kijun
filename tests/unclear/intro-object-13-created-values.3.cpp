// Probe of docs/UNCLEAR.md (S76). Run: clang++ -std=c++2c -pedantic-errors intro-object-13-created-values.3.cpp && ./a.out; echo $? (and the same with g++; also -O2 and -fsanitize=address,undefined through asan-run);
// kijun: build/kijun run tests/unclear/intro-object-13-created-values.3.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31 (diagnostics' line numbers count without these six header lines):
// clang++: rejected: static assertion expression is not an integral constant expression (note: cast from 'void *' is not allowed in a constant expression because the pointed object type 'int' is not similar to the target type 'float')
// g++: rejected: non-constant condition for static assertion (error: cast from 'void*' is not allowed in a constant expression because pointed-to type 'int' is not similar to 'float')
// kijun: ill-formed: the condition is not a constant expression, the conversion from void* to float* of a pointer to an int ([expr.const.core]/2, [expr.static.cast]/12; [intro.object]/16 creates nothing during constant evaluation)
#include <new>
constexpr bool f() { int x = 1; float* g = static_cast<float*>(operator new(sizeof(float), &x)); *g = 2.0f; return *g == 2.0f; }
static_assert(f());
int main() { return 0; }
