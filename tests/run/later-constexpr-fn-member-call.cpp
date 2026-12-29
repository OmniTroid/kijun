// expect: not in the reference yet
// [expr.const.core]/2, [expr.prim.this]: a constexpr member function called on a constexpr object, `this` in its body
// (slice 4; S52 stops)
struct S { int v; constexpr int get() const { return v; } };
constexpr S s{4};
static_assert(s.get() == 4);
int main() { return 0; }
