// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [dcl.init.aggr]/4, [basic.indet]/1 (S85): a member of an aggregate initialized by S() whose default constructor is user-provided
// (no zero-initialization): the folded member leaves its erroneous padding
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct S { E e; int k; constexpr S() : k(2) {} };
struct T { S s; int k; };
int main() { constexpr T t{S(), 3}; return rd(&t) == 0 ? 7 : 8; }
