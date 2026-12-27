// expect: exit 1
// [conv.ptr]/3, [basic.start.static]/2, [expr.const.core]/9: `B* p = &d;` is a constant expression (the conversion
// to a base class of an object with static storage duration, which constant evaluation treats as within its
// lifetime), so p is constant-initialized before the dynamic initialization of x, which reads it, and of d, whose
// constructor is user-provided (S46; before, dynamic initialization: x read a null pointer). The function is
// declared before the variables and defined after them, the subset lacking `extern`.
struct B { int b; };
struct D : B { int d; D() : d(2) { b = 1; } };
int f();
int x = f();
D d;
B* p = &d;
int f() { return p != nullptr; }
int main() { return x; }
