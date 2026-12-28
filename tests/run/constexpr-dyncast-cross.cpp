// expect: exit 0
// [expr.dynamic.cast]/9: the second step of the run-time check, a cross-cast to an unambiguous public base class of the
// most derived object, in a constant expression (S50)
struct B { virtual void g() const {} int b = 1; };
struct C { virtual void h() const {} int c = 2; };
struct D : B, C { int x = 3; };
constexpr D d{};
constexpr const B* pb = &d;
constexpr const C* pc = &d;
static_assert(dynamic_cast<const C*>(pb) == pc);
static_assert(dynamic_cast<const B*>(pc) == pb);
static_assert(dynamic_cast<const C*>(pb)->c == 2);
constexpr const C* q = dynamic_cast<const C*>(pb);
int main() { return q == pc ? 0 : 1; }
