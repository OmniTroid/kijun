// Probe of docs/UNCLEAR.md (S81). Run: clang++ -std=c++2c -pedantic-errors -O0 (and -O2) basic-indet-1-mixed-byte.1.cpp -o a.out && ./a.out; echo $?
// (and g++). Observed 2026-12-31: clang 21.1.8 exit 5 at -O0 and -O2; GCC 16.2.0 exit 29 at -O0 (bits 3 to 7 from the stack, filled
// with 0xff, 0x1d: GCC stores only the bit-field's byte bits it was given), 5 at -O2. kijun (without the attributes and volatile):
// erroneous behavior at the read of c (its value erroneous, [basic.indet]/1's rule for the byte).
struct B { unsigned a : 3; };
__attribute__((noinline)) static void dirty() { volatile unsigned char x[64]; for (int i = 0; i < 64; i++) x[i] = 0xff; }
__attribute__((noinline)) static int f() { B b{5}; unsigned char c = *static_cast<unsigned char*>(static_cast<void*>(&b)); return c; }
int main() { dirty(); return f(); }
