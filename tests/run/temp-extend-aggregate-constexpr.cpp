// expect: exit 0
// [class.temporary]/6, [expr.const.init]/8, [dcl.constexpr]/6: a constexpr aggregate whose reference member binds a
// temporary of a const-qualified type, which persists with it and is usable in constant expressions; also through
// a static_cast and a member aggregate, and with static storage duration in a block (S44)
struct T { const int& m; };
struct U { T t; int k; };
constexpr T t{1};
static_assert(t.m == 1);
constexpr T u{static_cast<const int&>(2)};
static_assert(u.m == 2);
constexpr U w{{4}, 5};
static_assert(w.t.m + w.k == 9);
constexpr int k = t.m;
int main() {
  static constexpr T s{3};
  static_assert(s.m == 3);
  return t.m + u.m + s.m + k - 7;
}
