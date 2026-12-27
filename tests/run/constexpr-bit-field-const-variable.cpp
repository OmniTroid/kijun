// expect: exit 5
// [expr.const.init]/6, /7: a const integer variable initialized by a constexpr object's bit-field is usable in
// constant expressions (S49; before, not in the reference yet), and so is a static data member's in-class initializer
struct S { int a; unsigned b : 3; };
constexpr S s{1, 13};
const int x = s.b;
static_assert(x == 5);
struct T { static const int m = s.b; static constexpr int n = S{0, 6}.b + 0; };
static_assert(T::m == 5 && T::n == 6);
int main() { return x; }
