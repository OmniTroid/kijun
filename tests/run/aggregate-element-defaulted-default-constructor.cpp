// expect: exit 3
// [dcl.init.aggr]/6.2, [dcl.init.list]/3.5, [dcl.init.general]/9.2: S's default constructor is defaulted on its first
// declaration, not user-provided, so value-initialization zero-initializes the element and the member first (S65 keeps
// it), and every read is 0. A static object keeps its zero-initialization ([basic.start.static]/2) under a user-provided
// one.
#include <new>
struct S { int x; S() = default; };
struct U { int x; U() {} };
struct A { S s; int k; };
struct B { U u; int k; };
B g = {};
int main() {
  S a[2] = {S()};
  A b = {};
  S* p = new S[3]{S()};
  int v = a[1].x + b.s.x + p[2].x + g.u.x + 3;
  delete[] p;
  return v;
}
