// expect: ill-formed
// [class.member.lookup]/3: the data member B::f hides the member function A::f
struct A { int f() { return 1; } }; struct B : A { int f; }; int main() { B b; return b.f(); }
