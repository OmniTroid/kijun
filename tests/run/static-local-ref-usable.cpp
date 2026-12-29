// expect: exit 7
// [expr.const.init]/5, /6, /7, [basic.def.odr]/5: a block variable of reference type with static storage duration,
// constant-initialized, is usable in constant expressions in its scope: a static_assert-declaration, an enumerator and a
// case label read it ([expr.const.init]/8: the temporary of const-qualified type it extends is potentially usable)
int g = 3;
int f(int k) {
  static const int& r = 4;
  static int& s = g;
  static_assert(r == 4);
  static_assert(&s == &g);
  enum E { e = r + 1 };
  switch (k) {
  case r: return e + 2;
  }
  return 0;
}
int main() { return f(4); }
