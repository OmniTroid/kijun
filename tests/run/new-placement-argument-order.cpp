// expect: exit 5
// expect rtl: exit 5
// [expr.call]/8 (S65): the initializations of the allocation function's parameters are indeterminately sequenced: the
// policy's order (`--order`), as written (`anbnban`, as Clang and GCC) or reversed (`nanbnab`); the bound is part of the
// size argument, the first ([expr.new]/20, /21)
extern "C" int putchar(int);
#include <new>
std::align_val_t al() { putchar('a'); return std::align_val_t(16); }
const std::nothrow_t& nt() { putchar('n'); return std::nothrow; }
int b() { putchar('b'); return 2; }
int main() {
  int* p = new (al(), nt()) int(3);
  int* q = new (nt()) int[b()];
  int* r = new (al(), nt()) int[b()];
  return *p + (q != nullptr) + (r != nullptr);
}
