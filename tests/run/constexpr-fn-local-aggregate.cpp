// expect: exit 128
// [expr.const.core]/2, [dcl.init.aggr]: objects of class type created within the evaluation without a constructor
// that is not trivial: a local aggregate built with a default member initializer, modified, copied and assigned by the
// trivial copy constructor and assignment operator, an array of aggregates, an aggregate parameter by value (S53;
// before, a stop)
struct S { int a; int b = 5; };
struct N { S s; int k[2]; };
constexpr int byval(S s) { s.a += 1; return s.a + s.b; }
constexpr int f() {
  S x = {1};
  x.b = 7;
  S y = x;
  y.a = 3;
  S arr[2] = {{1, 2}, {3}};
  arr[0] = y;
  N n = {{4}, {6}};
  n.k[1] = n.s.b + n.k[0];
  return x.a + x.b * 10 + y.a * 100 + arr[0].b * 1000 + arr[1].b * 10000 + byval(x) * 100000 + n.k[1] * 1000000;
}
static_assert(f() == 11957371);
constexpr int g() { S s{}; return s.a + s.b; }
static_assert(g() == 5);
int main() { return f() % 256 + g(); }
