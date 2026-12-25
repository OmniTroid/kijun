// expect: undefined
// [class.cdtor]/4: during the construction of D's B subobject, a virtual call through a class member
// access whose object expression refers to the complete object D, not to B or a base class subobject of
// it, is undefined.
struct D;
struct V { virtual int f() { return 1; } };
int call(D* d);
struct B : virtual V { B(D* d) { call(d); } };
struct D : B { int f() override { return 2; } D() : B(this) { } };
int call(D* d) { return d->f(); }
int main() { D d; return 0; }
