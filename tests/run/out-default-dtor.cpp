// expect: exit 0
// [dcl.fct.def.default]/5, [class.dtor]/13: a destructor explicitly defaulted after its first declaration destroys the
// members and then the base class subobjects, in the reverse order of their construction, as a user-written destructor
// with an empty body (S86)
extern "C" int putchar(int);
struct B { ~B() { putchar('b'); } };
struct M { char c; ~M() { putchar(c); } };
struct S : B { M m1{'1'}; M m2{'2'}; ~S(); };
S::~S() = default;
int main() { { S s; } putchar('\n'); return 0; }
