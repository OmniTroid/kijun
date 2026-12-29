// expect: ill-formed
// [expr.const.core]/2: the class result's union has `y` active, so `v.i` reads a non-active member
struct A {
  struct X { int i; int j; };
  struct Y { X x1; X x2; };
  union { int i; int arr[4]; Y y; };
};
constexpr A f() { A a; a.y.x1.i = 1; a.y.x1.j = 3; a.y.x2.i = 4; a.y.x2.j = 2; return a; }
constexpr A v = f();
static_assert(v.y.x1.j == 3 && v.y.x2.j == 2);
static_assert(v.i == 1);
int main() { return 0; }
