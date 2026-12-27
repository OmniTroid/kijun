// expect: ill-formed
// [class.virtual]/8: an overrider returning `const int` does not have the return type of the overridden
// function returning `int`; was accepted before S39
struct B { virtual int f() { return 1; } };
struct D : B { const int f() { return 2; } };
int main() { D d; return d.f(); }
