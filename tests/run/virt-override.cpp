// expect: exit 2
// [class.virtual]/2: B::f overrides A::f; [expr.call]/2: a call through a reference to A runs the
// final overrider in the dynamic type of the object, B ([defns.dynamic.type])
struct A { virtual int f() { return 1; } };
struct B : A { int f() override { return 2; } };
int main() { B b; A& a = b; return a.f(); }
