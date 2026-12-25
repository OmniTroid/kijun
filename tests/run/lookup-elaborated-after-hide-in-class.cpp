// expect: exit 7
// [basic.lookup.elab]/1, [class.member.lookup]/3: in a member function a data member hides a class of
// namespace scope; `struct P` still finds it
struct P { int v = 3; };
struct C { int P = 4; int f() { struct P p; return p.v + P; } };
int main() { C c; return c.f(); }
