// expect: ill-formed: line 5: the jump to this label bypasses an initialization
// [stmt.dcl]/2: a default constructor explicitly defaulted after its first declaration is user-provided, so not trivial ([class.default.ctor]/3): a jump past the declaration of an automatic variable of the class is ill-formed (S86)
struct S { int x; S(); };
S::S() = default;
int main() { switch (0) { case 1: ; S s; case 0: ; } return 0; }
