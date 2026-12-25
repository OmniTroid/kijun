// expect: exit 3
// [class.abstract]/4: a class whose every base class subobject has a final overrider that is not pure
// is not abstract
struct A { virtual int f() = 0; };
struct B { virtual int g() = 0; };
struct D : A, B { int f() override { return 1; } int g() override { return 2; } };
int main() { D d; A* pa = &d; B* pb = &d; return pa->f() + pb->g(); }
