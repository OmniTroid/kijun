// expect: not in the reference yet
// [class.virtual]/2: virtual functions in a class with a virtual base class, whose final overriders
// are found through shared subobjects, are not in the reference yet
struct V { virtual int f() { return 1; } };
struct A : virtual V { int f() override { return 2; } };
struct B : virtual V { };
struct D : A, B { };
int main() { D d; V* p = &d; return p->f() - 2; }
