// expect: ill-formed
// [class.access.base]/5: `D::g()` in the definition of D names the private static member function of
// its base class B, which D cannot access
class B { static int g() { return 2; } };
struct D : B { static inline int x = D::g(); };
int main() { return D::x; }
