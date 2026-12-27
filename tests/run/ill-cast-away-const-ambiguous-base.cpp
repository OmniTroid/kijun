// expect: ill-formed
// [expr.cast]/4: the static_cast of a static_cast followed by a const_cast to an ambiguous base class is ill-formed ([conv.ptr]/3)
struct A {};
struct I1 : A {};
struct I2 : A {};
struct D : I1, I2 {};
int main() { const D d{}; A* p = (A*)&d; (void)p; }
