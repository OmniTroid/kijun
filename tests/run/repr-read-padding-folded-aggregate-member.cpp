// expect: exit 7
// [dcl.init.aggr]/4, [dcl.init.general]/8 (S85): a member of an aggregate initialized by a call of a constexpr function returning
// S(): the folded subobject's padding ranges are by their offsets from it, and the aggregate's other steps leave them
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct S { E e; int k; };
constexpr S f() { return S(); }
struct T { S s; int k; };
int main() { constexpr T t{f(), 3}; return rd(&t) + 7; }
