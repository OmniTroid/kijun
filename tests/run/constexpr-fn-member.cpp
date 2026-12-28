// expect: exit 0
// [dcl.constexpr]/2: a constexpr member function, called at run time ([class.mfct]/1: inline)
struct S { constexpr int f() const { return 1; } };
int main() { return S().f() - 1; }
