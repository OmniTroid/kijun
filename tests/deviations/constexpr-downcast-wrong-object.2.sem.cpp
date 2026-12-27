// expect: ill-formed
// [expr.static.cast]/10: the B subobject of a D cast to another class E derived from B
struct B { int b; };
struct D : B { int d; };
struct E : B { int e; };
D d;
constexpr B* pb = &d;
constexpr E* pe = static_cast<E*>(pb);
int main() { return 0; }
