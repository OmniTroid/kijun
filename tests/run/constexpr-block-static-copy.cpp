// expect: exit 9
// [basic.start.static]/2, [expr.const.init]/7: a block variable with static storage duration constant-initialized
// from an automatic constexpr object or a const integer, which do not exist when constant initialization happens
// (the values are the initializer's, not read from the objects)
struct S { int a, b; };
int main() {
  constexpr S s{1, 2};
  static constexpr S t = s;
  const int k = 4;
  static const int m = k;
  constexpr int n = 2;
  static int o = n;
  return t.a + t.b + m + o;
}
