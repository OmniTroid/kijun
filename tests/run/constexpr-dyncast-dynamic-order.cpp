// expect: exit 0
// [I] MODEL.md 9.2 (S50), [expr.const.core]/9: the dynamic type of an object that is not usable in constant expressions
// is constexpr-unknown, so a dynamic_cast through a pointer to it that is not the implicit conversion of /3, /4 is not a
// constant expression, and the variables are initialized dynamically, in order; `y = f()` reads them before that
struct B { virtual void g() const {} int b = 1; };
struct D : B { int x = 3; };
int f();
int y = f();
D d;
B* pb = &d;
D* q = dynamic_cast<D*>(pb);
B* p2 = dynamic_cast<B*>(&d);
int f() { return (q == &d) + 2 * (p2 != &d); }
int main() { return y; }
