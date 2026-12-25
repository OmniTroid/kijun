// expect: ill-formed
// [class.virtual]/2: "if a virtual member function of a base class subobject has more than one final
// overrider the program is ill-formed"; the example of /14: VB1::f and VB2::f both override A::f for
// the A subobject Error's VB1 and VB2 share, and no function of Error overrides both.
struct A { virtual void f() { } };
struct VB1 : virtual A { void f() { } };
struct VB2 : virtual A { void f() { } };
struct Error : VB1, VB2 { };
int main() { return 0; }
