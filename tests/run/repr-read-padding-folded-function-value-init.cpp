// expect: exit 7
// [dcl.init.general]/5, /8, [stmt.return]/2, [dcl.constexpr]/4 (S85): a constexpr function at block scope returning S(): the
// value-initialization zero-initializes the result object, the automatic constexpr variable's, so byte 0 (the padding of the empty
// member) reads 0 through the folded form
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct S { E e; int k; };
constexpr S f() { return S(); }
int main() { constexpr S s = f(); return rd(&s) + 7; }
