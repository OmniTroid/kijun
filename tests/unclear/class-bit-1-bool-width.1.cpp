// docs/UNCLEAR.md, [class.bit]/1, [basic.fundamental]/10: the width of bool for bit-fields (S82).
// clang++ -std=c++2c -pedantic-errors class-bit-1-bool-width.1.cpp && ./a.out   (also -O2)
//   Clang 21.1.8: no diagnostic; prints "2 1 3 1 1 0", exit 0 (-O0 and -O2)
// g++ -std=c++2c -pedantic-errors class-bit-1-bool-width.1.cpp && ./a.out       (also -O2)
//   GCC 16.2.0: "warning: width of 'B::b' exceeds its type" (line 3 only); prints "2 1 3 1 1 0", exit 0 (-O0 and -O2)
#include <cstdio>
struct A { bool b : 4; char z; };
struct B { bool b : 9; char z; };
int main() {
  B x{}; x.b = true;
  unsigned char* p = static_cast<unsigned char*>(static_cast<void*>(&x));
  std::printf("%zu %zu %zu %zu %d %d\n", sizeof(A), alignof(A), sizeof(B), alignof(B), p[0], p[1]);
}
