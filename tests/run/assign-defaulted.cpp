// expect: exit 21
// [dcl.fct.def.default]/2, [class.copy.assign]/9: a copy assignment operator defaulted on its
// first declaration, `X& operator=(const X&)` or `X& operator=(X&)`, is not user-provided and is
// trivial when the members' are; it suppresses the implicit move assignment operator (/4), and
// a const lvalue reference binds the rvalue. A defaulted one in a class with a member whose
// operator is user-provided assigns member by member (/12).
extern "C" int putchar(int);
struct A { int a, b; A& operator=(const A&) = default; };
struct B { int x; B& operator=(B&) = default; };
struct M { int v; M& operator=(const M& o) { putchar('m'); v = o.v; return *this; } };
struct C { int k; M m; C& operator=(const C&) = default; };
int main() {
  A p{1, 2}, q{3, 4};
  p = q;
  p = A{5, 6};
  B r{1}, s{7};
  r = s;
  C c{1, {2}}, d{3, {4}};
  (c = d).k += 0;
  putchar('\n');
  return p.a + p.b + r.x + c.k - 3 + c.m.v - 1;
}
