// expect: exit 0
// expect rtl: exit 0
// [enum.udecl]/2 under both orders of the operands of `+` ([intro.execution]/10, unsequenced)
extern "C" int putchar(int);
enum class E { a = 'a', b = 'b' };
using enum E;
int p(E e) { putchar((int)e); return 1; }
int main() { int r = p(a) + p(b); putchar('\n'); return r == 2 ? 0 : 1; }
