// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [basic.indet]/1, [class.base.init]/9 (S85): a user-provided constexpr constructor initializing the members but the empty one:
// the automatic constexpr object's byte 0 keeps the erroneous value of automatic storage
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct S { E e; int k; constexpr S() : k(2) {} };
int main() { constexpr S s; return rd(&s) == 0 ? 7 : 8; }
