// Probe of docs/UNCLEAR.md (S81). Run: clang++ -std=c++2c -pedantic-errors -O0 (and -O2) basic-start-static-2-constant-padding.1.cpp -o a.out && ./a.out; echo $?
// (and g++). Observed 2026-12-31 with clang version 21.1.8 and g++ (GCC) 16.2.0: exit 5 at -O0 and -O2 (the padding bits of the
// constant-initialized b zero). kijun: exit 5 (tests/run/repr-read-bit-field.cpp).
struct B { unsigned a : 3; };
B b{5};
int main() { return *static_cast<unsigned char*>(static_cast<void*>(&b)); }
