// expect: ill-formed
// [class.member.lookup]/3: B::f hides A::f, which overload resolution does not see
struct A { int f(int) { return 1; } }; struct B : A { int f() { return 2; } }; int main() { B b; return b.f(1); }
