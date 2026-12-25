// expect: exit 5
// [class.member.lookup]/3: in a member function body, a member function of the class hides a
// class of namespace scope of the same name
struct T2 { int v; };
struct C { int T2() { return 5; } int f() { return T2(); } };
int main() { C c; return c.f(); }
