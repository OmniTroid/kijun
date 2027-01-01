// expect: exit 7
// [basic.start.static]/2 (S81's [I], S85): a static data member constant-initialized by a constexpr constructor: zero padding
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct S { E e; int k; constexpr S() : k(2) {} };
struct H { static constexpr S s{}; };
int main() { return rd(&H::s) + 7; }
