// expect: not in the reference yet: a read through a glvalue of type char or unsigned char of a byte of an object representation the machine does not know (padding, or a byte no scalar object within its lifetime occupies) is not in the reference yet
// [class.temporary]/6 (S85): the temporary a block variable of reference type declared static extends, initialized by a
// user-provided constexpr constructor that changes no padding: the temporary's padding when obtained is not known (CWG1634 leaves
// its storage duration open; MODEL.md 9.1's S81 [D]), and the folded form leaves it so
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct S { E e; int k; constexpr S(int x) : k(x) {} };
constexpr S f() { return S(1); }
int main() { static constexpr const S& r = f(); return rd(&r) + 7; }
