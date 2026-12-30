// expect: exit 7
// [new.syn] (S65): std::nothrow is one object with static storage duration, its address a constant ([expr.const.init]/2);
// a reference to it and a copy of it select the nothrow forms; a copy of the empty class std::nothrow_t reads no scalar
// ([class.copy.ctor]/15), so it is a constant expression though std::nothrow is not usable in constant expressions
// ([expr.const.core]/2, [expr.const.init]/6)
#include <new>
const std::nothrow_t* q = &std::nothrow;
constexpr const std::nothrow_t* cp = &std::nothrow;
static_assert(&std::nothrow == &std::nothrow);
constexpr std::nothrow_t copied = std::nothrow;
int main() {
  const std::nothrow_t& r = std::nothrow;
  int* p = new (r) int(2);
  int* p2 = new (copied) int[2]{1, 2};
  int v = *p + p2[1] + (&r == q) + (cp == q) + (q != nullptr);
  delete p;
  delete[] p2;
  return v;
}
