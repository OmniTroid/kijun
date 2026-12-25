// expect: ill-formed
// [class.virtual]/9: C::Y, the class in the covariant return type of C::f, is not complete at the locus
// of the declaration of C::f, and it is not C.
struct X {};
struct A { virtual X* f() { return 0; } };
struct C : A { struct Y; Y* f() override; struct Y : X {}; };
C::Y* C::f() { return 0; }
int main() { C c; A& a = c; return a.f() == 0 ? 0 : 1; }
