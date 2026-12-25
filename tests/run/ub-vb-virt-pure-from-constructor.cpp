// expect: undefined
// [class.abstract]/6: a virtual call of V's pure virtual function, from the constructor of A, for the
// object being created: through a V* to the shared V subobject, whose final overrider in A is pure.
struct V { virtual int f() = 0; V() { } };
struct A : virtual V { A() { V* p = this; p->f(); } };
struct D : A { int f() override { return 1; } };
int main() { D d; return 0; }
