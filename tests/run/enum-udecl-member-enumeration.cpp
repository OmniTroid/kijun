// expect: exit 0
// [enum.udecl]/1: a member enumeration designated by `S::E`, unscoped and scoped ([class.qual]/1, type-only)
struct S { enum E { a = 1 }; enum class F { b = 2 }; };
using enum S::E;
using enum S::F;
int main() { return a + (int)b == 3 ? 0 : 1; }
