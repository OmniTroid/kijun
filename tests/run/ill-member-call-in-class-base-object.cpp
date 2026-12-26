// expect: ill-formed
// [over.match.funcs.general]/5, [dcl.init.ref]/4, [conv.ptr]/3: `d.h()` in the definition of D, `h` a
// non-static member function of its base class B: the implicit object parameter `B&` is not
// reference-compatible with D, a pointer to D converting to a pointer to B only where D is complete
struct B { int h() { return 3; } };
struct D : B { static D d; static inline int y = d.h(); };
D D::d;
int main() { return D::y; }
