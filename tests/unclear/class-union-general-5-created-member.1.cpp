// [class.union.general]/5, [obj.lifetime]/5 (S87): the object representation of the member `u.e = E()` creates while `u.i` is active.
// clang++ -std=c++2c -pedantic-errors -O0|-O2 FILE && ./a.out; echo $?   (and -fsanitize=address,undefined through asan-run)
// Clang 21.1.8: exit 8 at -O0 and -O2, no sanitizer report (the byte keeps i's 1). GCC 16.2.0: exit 8 at -O0 and -O2, no report.
// kijun (reading (a), MODEL.md 9.4's S87 [I]): exit 8 (tests/run/union-pad-assign-empty-member.cpp).
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
int main() { U u; u.i = 1; u.e = E(); return rd(&u) + 7; }
