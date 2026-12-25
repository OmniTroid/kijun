// expect: ill-formed
// [class.virtual]/8: the class in the overrider's return type is no more cv-qualified
struct X {}; struct Y : X {};
struct A { virtual X* f(); };
struct C : A { const Y* f() override; };
int main() { return 0; }
