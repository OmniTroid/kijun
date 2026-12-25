// expect: ill-formed
// [class.virtual]/8: the overrider returns a pointer to a base class of the overridden function's
struct X {}; struct Y : X {};
struct A { virtual Y* f(); };
struct C : A { X* f() override; };
int main() { return 0; }
