// expect: exit 8
// [class.union.general]/5, [obj.lifetime]/5, [dcl.constexpr]/4 (S85, S87; MODEL.md 9.2's S85 [I], 9.4's S87 [I]): a constexpr
// constructor whose body makes another member of the union active by an assignment: `e` is created over `i`'s bytes with no
// initialization, so its byte is `i`'s byte 0, 1, in the constant mode as at run time; the folded form writes it. Clang 21's constant
// evaluator gives the byte 0 (exit 7), GCC 16 the old member's 1. Before S87 a stop (later-repr-read-padding-folded-union-active-member-changed.cpp)
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; constexpr U(int) : i(1) { e = E(); } };
int main() { constexpr U u(0); return rd(&u) + 7; }
