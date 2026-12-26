// expect: exit 0
// [namespace.udecl]/1, /2 (note): a using-declarator names an enumeration, scoped or not; the names of
// its enumerators are not bound by it, so they are named through the enumeration
namespace N {
  enum E { a = 1, b = 2 };
  enum class F { c = 3 };
}
using N::E;
int main() {
  using N::F;
  E e = E::b;
  F f = F::c;
  return (e == N::b && (int)f == 3 && E::a == 1) ? 0 : 1;
}
