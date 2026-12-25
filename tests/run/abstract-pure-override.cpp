// expect: exit 4
// [class.abstract]/5 (note): a pure virtual function may override one that is not pure; the class
// C that overrides it again is not abstract ([class.abstract]/4)
struct A { virtual int f() { return 1; } };
struct B : A { int f() override = 0; };
struct C : B { int f() override { return 3; } };
int main() { C c; A& a = c; return a.f() + c.A::f(); }
