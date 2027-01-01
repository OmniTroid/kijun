// expect: exit 7
// [basic.start.static]/2 (S81's [I], S85): a constant-initialized object with static storage duration has zero padding; its
// user-provided constexpr constructor changes none, so its folded form (the constant mode's result object beginning zero,
// Eval.resultPad) leaves it zero
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct S { E e; int k; constexpr S() : k(2) {} };
constexpr S s;
S t;
int main() { return rd(&s) + rd(&t) + 7; }
