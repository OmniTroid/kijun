// expect: exit 21
// [dcl.fct.def.default]/5, [class.copy.assign]/12: a copy assignment operator explicitly defaulted after its first
// declaration assigns the base class subobject and the members in order, each by its selected operator, and returns *this
// (S86)
extern "C" int putchar(int);
struct B { int b = 1; B& operator=(const B& o) { putchar('b'); b = o.b; return *this; } };
struct M { int v = 2; M& operator=(const M& o) { putchar('m'); v = o.v; return *this; } };
struct S : B { int x = 3; M m; int a[2] = {4, 5}; S& operator=(const S&); };
S& S::operator=(const S&) = default;
int main() {
  S s, t;
  t.b = 6; t.x = 7; t.m.v = 8; t.a[1] = 0;
  S& r = (s = t);
  putchar('\n');
  return (&r == &s) + s.b + s.x + s.m.v + s.a[0] + s.a[1] - 5;
}
