// expect: exit 29
// [expr.const.core]/2, [expr.delete]/5, /10 (S63): an object of a polymorphic class deleted through a pointer to its base
// class within a constant evaluation, its virtual destructor's final overrider run
struct B { constexpr virtual ~B() {} constexpr virtual int g() const { return 1; } };
struct D : B { int* q; constexpr D(int* x) : q(x) {} constexpr ~D() { *q = 9; } constexpr int g() const { return 2; } };
constexpr int f() { int k = 0; B* p = new D(&k); int r = p->g(); delete p; return r * 10 + k; }
static_assert(f() == 29);
int main() { return f(); }
