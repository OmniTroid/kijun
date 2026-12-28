// expect: exit 0
// [expr.typeid]/4, [expr.const.core]/2: typeid of a glvalue of a polymorphic class that refers to a constexpr object, a
// subobject of one or a temporary created within the evaluation is a constant expression designating the type_info
// object of the most derived object's type; [type.info]: operator== of two type_info objects is constexpr, true if they
// describe the same type, and != is its negation ([over.match.oper]/10) (S50; before, not in the reference yet)
#include <typeinfo>
struct B { virtual void g() const {} int b = 1; };
struct C { virtual void h() const {} int c = 2; };
struct D : B, C { int x = 3; };
struct E : B { };
struct H { int i = 5; D d; E e[2]; };
constexpr D d{};
constexpr E e{};
constexpr H h{};
constexpr const B* pb = &d;
constexpr const C* pc = &d;
constexpr const B* pe = &e;
static_assert(typeid(d) == typeid(D));
static_assert(typeid(*pb) == typeid(D));
static_assert(typeid(*pc) == typeid(D));
static_assert(typeid(*pe) == typeid(E));
static_assert(typeid(*pb) != typeid(B));
static_assert(typeid(*pb) != typeid(*pe));
static_assert(typeid(d) == typeid(const D));
static_assert(typeid(static_cast<const B&>(h.d)) == typeid(D));
static_assert(typeid(static_cast<const B&>(h.e[1])) == typeid(E));
static_assert(typeid(static_cast<const B&>(D{})) == typeid(D));
static_assert(typeid(static_cast<const C&>(D{})) != typeid(C));
constexpr const std::type_info& r = typeid(*pb);
static_assert(r == typeid(D) && r != typeid(E));
constexpr bool same = typeid(*pb) == typeid(*pc);
static_assert(same);
int main() { return r == typeid(D) && same ? 0 : 1; }
