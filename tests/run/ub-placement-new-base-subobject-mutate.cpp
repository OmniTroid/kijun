// expect: undefined
// [basic.life]/7's example (S74): `new (this) D2` reuses the storage of the D1 whose base class subobject *this is, ending its
// lifetime; the call f() is a member function call for an object whose lifetime has ended
#include <new>
struct B { virtual int f() { return 0; } int mutate(); virtual ~B() {} };
struct D1 : B { int f() override { return 1; } };
struct D2 : B { int f() override { return 2; } };
int B::mutate() { new (this) D2; return f(); }
int main() { void* p = operator new(sizeof(D1) + sizeof(D2)); B* pb = new (p) D1; return pb->mutate(); }
