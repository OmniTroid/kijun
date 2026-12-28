// expect: exit 0
// [expr.dynamic.cast]/9: a downcast of a pointer to a base class subobject of a constexpr object, the first step of
// the run-time check, is a constant expression (S50)
struct B { virtual void g() const {} int b = 1; };
struct C { virtual void h() const {} int c = 2; };
struct D : B, C { int x = 3; };
struct E : D { int y = 4; };
constexpr E e{};
constexpr const B* pb = &e;
constexpr const C* pc = &e;
static_assert(dynamic_cast<const D*>(pb) == &e);
static_assert(dynamic_cast<const E*>(pc) == &e);
static_assert(dynamic_cast<const D*>(pc)->x == 3);
constexpr const E* q = dynamic_cast<const E*>(pb);
static_assert(q->y == 4 && q == &e);
int main() { return q->y == 4 ? 0 : 1; }
