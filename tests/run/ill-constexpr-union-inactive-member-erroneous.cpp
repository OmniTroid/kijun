// expect: ill-formed
// [expr.const.const]/4, [intro.object]/12's example `v4`: the constituent values of the active member `y` include `y.x1.j`
// and `y.x2.i`, which have erroneous values ([basic.indet]/1)
struct A {
  struct X { int i; int j; };
  struct Y { X x1; X x2; };
  union { int i; int arr[4]; Y y; };
};
constexpr A f() { A a; a.y.x1.i = 1; a.y.x2.j = 2; return a; }
constexpr A v4 = f();
int main() { return 0; }
