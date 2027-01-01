// expect: exit 7
// [class.temporary]/6, [dcl.init.general]/8 (S85): the temporary a block variable of reference type declared static extends,
// initialized by a constexpr function returning S(): its padding, not known when obtained (CWG1634 leaves its storage duration
// open), is zeroed by the value-initialization, which the folded form writes
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct S { E e; int k; };
constexpr S f() { return S(); }
int main() { static constexpr const S& r = f(); return rd(&r) + 7; }
