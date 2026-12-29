// expect: exit 4
// [expr.const.core]/2, [expr.prim.this]: a constexpr member function called on a constexpr object, `this` in its body
// ("in a constexpr function that is being evaluated as part of E"), and on a local (S56; before, S52 to S55 stopped)
struct S { int v; constexpr int get() const { return v; } constexpr int twice() const { return get() * 2; } };
constexpr S s{4};
static_assert(s.get() == 4);
static_assert(s.twice() == 8);
constexpr int f() { S t{3}; return t.get() + t.twice(); }
static_assert(f() == 9);
int main() { return s.get(); }
