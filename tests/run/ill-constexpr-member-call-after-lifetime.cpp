// expect: ill-formed
// [basic.life]/7, [basic.compound]/6, [expr.const.core]/2: a virtual member function called through a pointer to a local of
// a polymorphic class created within the evaluation whose block has ended (its lifetime and storage with it)
struct A { constexpr virtual int f() const { return 1; } constexpr virtual ~A() {} };
constexpr int g() { A* p = nullptr; { A a; p = &a; } return p->f(); }
static_assert(g() == 1);
int main() { return 0; }
