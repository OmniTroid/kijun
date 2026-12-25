// expect: exit 63
// A user-declared constructor makes a class not an aggregate ([dcl.init.aggr]/1); an
// aggregate's elements of such a class are copy-initialized from their clauses, or from {}
// by the default constructor ([dcl.init.aggr]/6); arrays of them; value-initialization with
// a defaulted default constructor zeroes first ([dcl.init.general]/9)
struct V {
  int v;
  V() : v(42) {}
  V(int x) : v(x) {}
};
struct Agg { V a; int n; V b; };
struct Z { int a; int b = 3; Z() = default; Z(int x) : a(x) {} };
int main() {
  int r = 0;
  Agg g = {5, 6};
  if (g.a.v == 5 && g.n == 6 && g.b.v == 42) r += 1;
  Agg h{};
  if (h.a.v == 42 && h.n == 0) r += 2;
  V arr[3] = {1, 2};
  if (arr[0].v == 1 && arr[2].v == 42) r += 4;
  V def[2];
  if (def[1].v == 42) r += 8;
  Z z{};
  if (z.a == 0 && z.b == 3 && Z().a == 0) r += 16;
  Z w(5);
  if (w.a == 5 && w.b == 3) r += 32;
  return r;
}
