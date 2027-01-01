// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [dcl.init.general]/9.1, [dcl.fct.def.default]/5: the temporary `S()` of a class whose default constructor is explicitly
// defaulted after its first declaration is not zero-initialized (S86)
struct S { int x; S(); };
S::S() = default;
int main() { return S().x; }
