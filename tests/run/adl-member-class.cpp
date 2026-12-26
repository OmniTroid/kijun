// expect: exit 0
// [basic.lookup.argdep]/3: the associated entities of a member class are the class and the class of
// which it is a member; of a member enumeration, it and its class; their innermost enclosing
// namespace is associated (/4)
namespace N {
  struct O { struct I { }; enum E { e }; };
  int f(O::I) { return 1; }
  int g(O::E) { return 2; }
}
int main() {
  N::O::I i;
  if (f(i) != 1) return 1;
  if (g(N::O::e) != 2) return 2;
  return 0;
}
