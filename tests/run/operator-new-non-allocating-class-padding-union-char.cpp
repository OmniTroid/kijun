// expect: exit 10
// [expr.static.cast]/12, [basic.lval]/11 (S84): as operator-new-non-allocating-class-padding-union-no-active-member.cpp through char*:
// the conversion from void* gives no pointer to the inactive member c, so *p reads U's byte 0
#include <new>
struct U { union { char c; int i; }; int k; };
int main() {
  alignas(U) unsigned char buf[8] = {3, 0, 0, 0, 1, 0, 0, 0};
  U* q = static_cast<U*>(operator new(sizeof(U), &buf));
  int k = q->k;
  char* p = static_cast<char*>(static_cast<void*>(q));
  return *p + 7 + k - 1;
}
