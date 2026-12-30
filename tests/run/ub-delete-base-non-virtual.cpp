// expect: undefined
// [expr.delete]/3 (S63): the static type B is not similar to the dynamic type D and has no virtual destructor
struct B { ~B() {} };
struct D : B { int x; ~D() {} };
int main() { B* p = new D; delete p; return 0; }
