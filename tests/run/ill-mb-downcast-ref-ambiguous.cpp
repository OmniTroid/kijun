// expect: ill-formed
// [expr.static.cast]/2: no valid standard conversion from a pointer to D to a pointer to the
// ambiguous base A exists, so the cast to D& is ill-formed
struct A { int a; };
struct B : A { };
struct C : A { };
struct D : B, C { };
int main() { D d; C& rc = d; A& ra = rc; D& rd = static_cast<D&>(ra); return 0; }
