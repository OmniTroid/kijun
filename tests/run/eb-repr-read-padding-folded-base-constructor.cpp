// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [class.base.init]/9, [basic.indet]/1 (S85): a base class subobject initialized by a user-provided constexpr constructor that
// leaves its empty member default-initialized: the automatic constexpr object's byte 0 erroneous
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct S { E e; int k; constexpr S(int x) : k(x) {} };
struct D : S { int m; constexpr D() : S(1), m(2) {} };
int main() { constexpr D d; return rd(&d) == 0 ? 7 : 8; }
