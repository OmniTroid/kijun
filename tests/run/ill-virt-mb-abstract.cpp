// expect: ill-formed
// [class.abstract]/4: D is abstract, the final overrider of B::g in its B subobject being pure,
// though it overrides A::f; so no object of it is created ([basic.def]/5)
struct A { virtual void f() = 0; };
struct B { virtual void g() = 0; };
struct D : A, B { void f() override { } };
int main() { D d; return 0; }
