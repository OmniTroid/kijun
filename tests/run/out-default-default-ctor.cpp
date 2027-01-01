// expect: exit 7
// [dcl.fct.def.default]/5: a default constructor explicitly defaulted after its first declaration is user-provided and
// implicitly defined where it is defaulted: as a user-written default constructor with no ctor-initializer and an empty
// compound-statement ([class.default.ctor]/4), so the base class subobject and the members are initialized in order,
// each by its default member initializer or default constructor (S86)
extern "C" int putchar(int);
struct B { B() { putchar('b'); } };
struct M { int v; M() : v(2) { putchar('m'); } };
struct S : B { int x = 5; M m; S(); };
S::S() = default;
int main() { S s; putchar('\n'); return s.x + s.m.v; }
