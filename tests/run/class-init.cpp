// expect: exit 255
// [dcl.init.aggr]: aggregate initialization, brace elision, designated initializers and
// members without an initializer
struct S1 { int a, b; };
struct S2 { S1 s, t; };
struct M { char tag; int v[3]; S1 inner; };
struct E {};
struct A { E e; int i; };
S2 g = {1, 2, 3};            // static storage: the rest is zero
int sum(S1 s) { return s.a + s.b; }
S1 make(int x) { return {x, x + 1}; }   // [stmt.return]/2
int main() {
  int r = 0;
  S2 x[2] = { 1, 2, 3, 4, 5, 6, 7, 8 };   // [dcl.init.aggr]/15
  S2 y[2] = { { { 1, 2 }, { 3, 4 } }, { { 5, 6 }, { 7, 8 } } };
  if (x[1].t.b == 8 && y[1].t.b == 8 && x[0].t.a == y[0].t.a && g.t.a == 3 && g.t.b == 0) r += 1;
  M m = { 'q', {1, 2}, {.b = 9} };
  if (m.tag == 'q' && m.v[1] == 2 && m.v[2] == 0 && m.inner.a == 0 && m.inner.b == 9) r += 2;
  M n = { 'r', 4, 5, 6, 7 };              // braces elided for v and inner
  if (n.v[2] == 6 && n.inner.a == 7 && n.inner.b == 0) r += 4;
  S1 d{.a = 1, .b = 2}, z{}, w = {.b = 4};
  if (d.a + d.b == 3 && z.a == 0 && z.b == 0 && w.a == 0 && w.b == 4) r += 8;
  S1 arr[] = { {1, 2}, d, 5, 6 };         // [dcl.init.aggr]/11: three elements
  if (sizeof arr == 3 * sizeof(S1) && arr[1].b == 2 && arr[2].a == 5 && arr[2].b == 6) r += 16;
  A a = { {}, 7 };                         // [dcl.init.aggr]/17
  if (a.i == 7) r += 32;
  if (sum({3, 4}) == 7 && make(5).b == 6 && S1{8, 9}.a == 8 && S1().b == 0) r += 64;
  S1 s = S1{1, 2};
  s = {10, 20};                            // [expr.assign]/8
  int k = 3;
  k = {};
  if (s.a == 10 && s.b == 20 && k == 0) r += 128;
  return r;
}
