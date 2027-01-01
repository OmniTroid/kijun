// expect: exit 7
// [class.base.init]/7, [dcl.init.general]/5, /8 (S83, S85): a constexpr constructor's mem-initializer `e()` value-initializes the
// member of an empty class, zero over its byte; the folded form of the automatic constexpr object writes that range
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct S { E e; int k; constexpr S() : e(), k(2) {} };
int main() { constexpr S s; return rd(&s) + 7; }
