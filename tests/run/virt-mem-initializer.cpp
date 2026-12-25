// expect: exit 3
// [class.cdtor]/4: a virtual call in the mem-initializer of a member, after the base class subobject is
// initialized ([class.base.init]/15), calls the final overrider in the class under construction
struct A { int k = 4; virtual int f() { return k; } };
struct B : A { int m; B() : m(f()) {} int f() override { return 3; } };
int main() { B b; return b.m; }
