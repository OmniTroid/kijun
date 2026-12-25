// expect: exit 13
// [class.virtual]/8, /9: a covariant return type of lvalue references, the result converted to X&
struct X { int x = 1; };
struct Y : X { virtual int g() { return 2; } int y = 3; };
X gx;
struct A { virtual X& f() { return gx; } };
struct C : A { Y yy; Y& f() override { return yy; } };
int main() { C c; A& a = c; A b; X& p = a.f(); return p.x * 10 + (&p == &c.yy) + 2 * (&b.f() == &gx); }
