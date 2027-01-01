// expect: exit 7
// [dcl.init.aggr]/4, [dcl.init.general]/8 (S85): a base class subobject of an aggregate initialized by a call of a constexpr
// function returning S(): the folded base class subobject's padding (its non-virtual part) is zero
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct S { E e; int k; };
constexpr S f() { return S(); }
struct D : S { int m; };
int main() { constexpr D d{f(), 2}; return rd(&d) + 7; }
