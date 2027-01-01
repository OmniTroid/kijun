// expect: exit 13
// [dcl.fct.def.default]/5, [class.copy.ctor]/15: a copy constructor explicitly defaulted after its first declaration copies
// the base class subobject and the members in order, each by its selected constructor (S86); it is user-provided, so not
// trivial ([class.copy.ctor]/12)
extern "C" int putchar(int);
struct B { int b; B() : b(1) {} B(const B& o) : b(o.b + 1) { putchar('b'); } };
struct M { int v; M() : v(3) {} M(const M& o) : v(o.v + 4) { putchar('m'); } };
struct S : B { int x; M m; S() : x(5) {} S(const S&); };
S::S(const S&) = default;
int main() { S a; S b(a); putchar('\n'); return b.b + b.x + b.m.v - 1; }
