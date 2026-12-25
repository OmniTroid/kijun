// expect: exit 0
// [class.abstract]/4 with a shared subobject: V::f is pure; B overrides it, A does not, so A is
// abstract and D : A, B is not, B::f being the final overrider for the V subobject they share; a call
// through A* runs B::f.
struct V { V(int) { } virtual int f() = 0; };
struct A : virtual V { };
struct B : virtual V { B() : V(1) { } int f() override { return 3; } };
struct D : A, B { D() : V(2) { } };
int main() { D d; A* a = &d; V* v = &d; return a->f() + v->f() - 6; }
