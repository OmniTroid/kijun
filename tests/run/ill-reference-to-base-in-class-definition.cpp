// expect: ill-formed
// [dcl.init.ref]/4, [conv.ptr]/3: `f(d)` in the definition of D binds `B&` to an lvalue of D, which is
// not complete there, so B is not reference-compatible with D and no conversion binds it (Clang
// rejects it; GCC 16 stops with an internal compiler error)
struct B { int a; };
int f(B&) { return 5; }
struct D : B { static D d; static inline int x = f(d); };
D D::d;
int main() { return D::x; }
