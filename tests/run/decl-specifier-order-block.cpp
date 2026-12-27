// expect: exit 3
// [dcl.spec.general]/1: static and constexpr after a type name or a class-specifier in a block ([dcl.stc]/4)
struct S { int a; };
int count() {
  S static calls;
  return ++calls.a;
}
int main() {
  S constexpr bs{1};
  int const static constexpr by = 2;
  unsigned static int bz;
  struct L { int q; } static constexpr bl{3};
  static_assert(bs.a == 1 && by == 2 && bl.q == 3);
  count();
  count();
  return count() + bz;
}
