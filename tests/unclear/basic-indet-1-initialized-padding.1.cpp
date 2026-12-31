// Probe of docs/UNCLEAR.md (S81). Run: clang++ -std=c++2c -pedantic-errors -O0 (and -O2) basic-indet-1-initialized-padding.1.cpp -o a.out && ./a.out; echo $?
// (and g++). Observed 2026-12-31: clang 21.1.8 exit 5 at -O0 and -O2; GCC 16.2.0 exit 181 at -O0 (the five padding bits of byte 0
// hold the stack's), 5 at -O2. kijun: erroneous behavior (tests/run/eb-repr-read-bit-field-automatic.cpp).
struct B { unsigned a : 3; };
static unsigned char rd(const void* p) { return *static_cast<const unsigned char*>(p); }
int main() { B b{5}; return rd(&b); }
