// expect: exit 0
// [intro.object]/6, [expr.dynamic.cast]/8, /9: a member subobject and an array element are most derived objects; the
// dynamic type of a subobject of a constexpr object is known (S50)
struct B { virtual void g() const {} int b = 1; };
struct D : B { int x = 3; };
struct E : B { };
struct H { int i = 5; D d; E e[2]; };
constexpr H h{};
constexpr const B* p = &h.d;
constexpr const B* q = &h.e[1];
static_assert(dynamic_cast<const void*>(p) == &h.d);
static_assert(dynamic_cast<const void*>(q) == &h.e[1]);
static_assert(dynamic_cast<const D*>(p) == &h.d);
static_assert(dynamic_cast<const D*>(q) == nullptr);
static_assert(dynamic_cast<const E*>(q) == h.e + 1);
constexpr D arr[3]{};
static_assert(dynamic_cast<const D*>(static_cast<const B*>(arr + 2)) == &arr[2]);
int main() { return 0; }
