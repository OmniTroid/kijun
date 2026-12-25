// expect: ill-formed
// [class.virtual]/8: the return type of an overrider is identical or covariant
struct B { virtual int f(); };
struct D : B { char f(); };
int B::f() { return 0; }
char D::f() { return 0; }
int main() { return 0; }
