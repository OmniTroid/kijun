// expect: ill-formed
// [class.virtual]/8: the class in the overridden function's return type is an accessible base class of
// the overrider's
struct X {}; struct Y : private X {};
struct A { virtual X* f(); };
struct C : A { Y* f() override; };
int main() { return 0; }
