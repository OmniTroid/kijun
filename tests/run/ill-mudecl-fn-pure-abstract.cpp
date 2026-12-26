// expect: ill-formed
// [class.abstract]/3, /4: D, whose using-declarator names the pure virtual B::f, has B::f as the final
// overrider of its B subobject, so it is abstract and no object of it is created
struct B { virtual int f() = 0; };
struct D : B { using B::f; };
int main() { D d; return 0; }
