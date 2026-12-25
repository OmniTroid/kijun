// expect: ill-formed
// [class.member.lookup]/5, /6: S(x,C) has an invalid declaration set, A::x and B::x differing
struct A { int x; };
struct B { float x; };
struct C : public A, public B { };
int main() { C c; c.x = 0; return 0; }
