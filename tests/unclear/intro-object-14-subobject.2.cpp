// Probe of docs/UNCLEAR.md (S71). Run: clang++ -std=c++2c -pedantic-errors intro-object-14-subobject.2.cpp -o a.out && ./a.out; echo $? (and the same with g++; also -O2, -fsanitize=address,undefined through asan-run)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted, exit 0 (-O0, -O2, no sanitizer report); g++: the same
// kijun: exit 0 (tests/run/implicit-object-other-type-after-choice.cpp)
struct S { int a; int b; };
int main() { void* p = operator new(sizeof(S)); int* q = static_cast<int*>(p); S* s = static_cast<S*>(p); *q = 1; s->b = 2; int r = s->a + s->b; operator delete(p); return r - 3; }
