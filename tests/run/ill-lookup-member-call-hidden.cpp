// expect: ill-formed
// [class.member.lookup]/5, [over.match.funcs.general]/1: the lookup set of `f` in D is D::f, which
// hides B::f(); the call has no viable candidate
struct B { int f() { return 1; } };
struct D : B { int f(int) { return 2; } };
int main() { D d; return d.f(); }
