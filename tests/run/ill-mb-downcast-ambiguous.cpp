// expect: ill-formed
// [expr.static.cast]/10: no valid standard conversion from a pointer to D to a pointer to the
// ambiguous base A exists ([conv.ptr]/3), so the cast to D* is ill-formed
struct A { int a; };
struct B : A { };
struct C : A { };
struct D : B, C { };
int main() { D d; B* pb = &d; A* pa = pb; D* pd = static_cast<D*>(pa); return pd != 0; }
