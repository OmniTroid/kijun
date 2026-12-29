// expect: exit 10
// [intro.object]/12, [expr.const.const]/4: a class result whose union's active member `y` has every constituent value
// (the example's `v4` with all four written): its constituent values are those of `y` only
struct A {
  struct X { int i; int j; };
  struct Y { X x1; X x2; };
  union { int i; int arr[4]; Y y; };
};
constexpr A f() { A a; a.y.x1.i = 1; a.y.x1.j = 3; a.y.x2.i = 4; a.y.x2.j = 2; return a; }
constexpr A v = f();
static_assert(v.y.x1.j == 3 && v.y.x2.j == 2);
int main() { return v.y.x1.i + v.y.x1.j + v.y.x2.i + v.y.x2.j; }
