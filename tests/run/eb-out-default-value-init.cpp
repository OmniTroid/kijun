// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [dcl.init.general]/9.1: a default constructor explicitly defaulted after its first declaration is user-provided
// ([dcl.fct.def.default]/5), so `S()` default-initializes the object without zero-initializing it first, and `s.x` has an
// erroneous value ([basic.indet]/1) (S86)
struct S { int x; S(); };
S::S() = default;
int main() { S s = S(); return s.x; }
