// expect: ill-formed
// [conv.ptr]/3: a pointer to D converts to a pointer to its base class B only where D is a complete
// class type; in the initializer of a static data member of D, not a complete-class context
// ([class.mem.general]/10, /11), D is incomplete, so `&d` does not convert to `B*`
struct B { int a; };
struct D : B { static D d; static inline B* p = &d; };
D D::d;
int main() { return D::p == &D::d ? 3 : 4; }
