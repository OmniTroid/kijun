// expect: exit 7
// [basic.start.term]/3, [expr.const.defns]/3: objects with static storage duration not usable in constant expressions whose
// user-provided constexpr destructors modify only the objects have constant destruction, found at the start of termination
// on their values then (S58), and are destroyed after every other object with static storage duration: the hypothetical
// destruction reads the object through a pointer to itself, a constexpr variable through a pointer to it, a string literal
// object and a union's active member ([expr.const.core]/2: an lvalue-to-rvalue conversion of an object usable in constant
// expressions or whose lifetime began within the evaluation), and a polymorphic object's virtual constexpr destructors run
// as at run time. No other object observes the order here.
extern "C" int putchar(int);
constexpr int k = 8;
struct D {
  int v; D* self; const int* pk; const char* s;
  union { int i; char c; };
  constexpr ~D() { v = self->v + *pk + s[0] - 'a' + i; }
};
struct P { int v; constexpr P(int x) : v(x) {} constexpr virtual ~P() { v = 0; } virtual int f() const { return v; } };
struct Q : P { constexpr Q(int x) : P(x) {} constexpr ~Q() override { v = 9; } };
D d{1, &d, &k, "abc", {2}};
Q q{4};
D e{5, &e, &k, "b", {}};
int main() { return d.v + q.f() + e.i + (e.s[0] - 'b') + (d.self == &d ? 2 : 0); }
