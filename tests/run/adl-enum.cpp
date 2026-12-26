// expect: exit 0
// [basic.lookup.argdep]/3: an enumeration's associated entity is the enumeration, whose namespace is
// associated (/4); a scoped one too
namespace N {
  enum E { a, b };
  enum class F { c };
  int f(E e) { return e + 1; }
  int f(F) { return 7; }
}
int main() {
  if (f(N::b) != 2) return 1;
  if (f(N::F::c) != 7) return 2;
  return 0;
}
