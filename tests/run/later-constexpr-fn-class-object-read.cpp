// expect: not in the reference yet
// [expr.const.core]/2: a constexpr function reading a member of a constexpr object of class type whose lifetime did not
// begin within the evaluation (slice 2; S52 stops)
struct S { int v; };
constexpr S s{4};
constexpr int f() { return s.v + 1; }
static_assert(f() == 5);
int main() { return 0; }
