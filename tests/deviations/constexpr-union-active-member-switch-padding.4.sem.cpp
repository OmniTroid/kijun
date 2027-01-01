// expect: exit 7
// [class.union.general]/5, [class.union.anon]/1, [obj.lifetime]/5 (S87): an anonymous union member's active member changed in a constexpr
// constructor, for an automatic and a static object: each byte is `i`'s byte 0, 3 (3 + 3 + 1). Clang 21 exit 1 (both bytes 0), GCC 16 exit 7
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct S { union { E e; int i; }; constexpr S() : i(3) { e = E(); } };
int main() { constexpr S s; static constexpr S t; return rd(&s) + rd(&t) + 1; }
