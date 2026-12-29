// expect: exit 3
// [dcl.constexpr]/6, [expr.const.defns]/3: a constexpr variable of a polymorphic class with a constexpr virtual destructor
// has constant destruction: its hypothetical destruction is evaluated on an object with the records of its completed
// construction (S56)
struct A { int v; constexpr A(int x) : v(x) {} constexpr virtual ~A() { } };
struct B : A { constexpr B(int x) : A(x) {} constexpr ~B() override { } };
constexpr B cb(3);
static_assert(cb.v == 3);
int main() { return cb.v; }
