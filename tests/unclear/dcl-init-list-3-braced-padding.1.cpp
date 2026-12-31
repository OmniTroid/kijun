// Probe of docs/UNCLEAR.md (S81). Run: clang++ -std=c++2c -pedantic-errors -O0 (and -O2) dcl-init-list-3-braced-padding.1.cpp -o a.out && ./a.out; echo $?
// (and g++). Observed 2026-12-31: clang 21.1.8 and GCC 16.2.0 exit 0 at -O0 and -O2 (both zero the whole object for B b{} too, after the
// stack was filled with 0xff). kijun (without the attributes and volatile): erroneous behavior at f()'s byte (B b{} is aggregate
// initialization, its padding erroneous), 0 for g()'s (value-initialization zero-initializes).
struct B { unsigned a : 3; };
static unsigned char rd(const void* p) { return *static_cast<const unsigned char*>(p); }
__attribute__((noinline)) static void dirty() { volatile unsigned char x[64]; for (int i = 0; i < 64; i++) x[i] = 0xff; }
__attribute__((noinline)) static int f() { B b{}; return rd(&b); }
__attribute__((noinline)) static int g() { B b = B(); return rd(&b); }
int main() { dirty(); int x = f(); dirty(); int y = g(); return x + 10 * y; }
