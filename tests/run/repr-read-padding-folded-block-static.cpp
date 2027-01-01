// expect: exit 7
// [basic.start.static]/2, [stmt.dcl]/3 (S81's [I], S85): a block variable with static storage duration constant-initialized by a
// constexpr constructor: zero padding, which its folded form leaves
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct S { E e; int k; constexpr S() : k(2) {} };
int main() { static constexpr S s; static S t; return rd(&s) + rd(&t) + 7; }
