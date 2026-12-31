// Probe of docs/UNCLEAR.md (S81). Run: clang++ -std=c++2c -pedantic-errors -O0 (and -O2) basic-life-2-ended-storage-bytes.2.cpp -o a.out && ./a.out; echo $?
// (and g++). Observed 2026-12-31: clang 21.1.8 and GCC 16.2.0 exit 0 at -O0 and -O2 (the byte of the new E is the old one's, zero).
// kijun: not in the reference yet (tests/run/later-repr-read-padding-reused-storage.cpp).
#include <new>
struct E { };
E e;
int main() { new (&e) E; return *static_cast<unsigned char*>(static_cast<void*>(&e)); }
