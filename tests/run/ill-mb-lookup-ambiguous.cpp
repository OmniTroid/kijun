// expect: ill-formed
// [class.mi]/5, [class.member.lookup]/6: `next` without a qualifier is ambiguous in C::f, its lookup
// set holding the members of two L subobjects, used with an implicit (*this) ([expr.ref]/9)
class L { public: int next; };
class A : public L { };
class B : public L { };
class C : public A, public B { public: void f(); };
void C::f() { next = 1; }
int main() { C c; c.f(); return 0; }
