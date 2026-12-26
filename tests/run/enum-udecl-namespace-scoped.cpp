// expect: exit 0
// [enum.udecl]/2: a using-enum-declaration at namespace scope is equivalent to a using-declaration for each
// enumerator of the scoped enumeration it designates; unqualified lookup finds them ([basic.lookup.general]/3)
enum class E { a = 1, b = 2 };
using enum E;
int main() { E x = b; return (int)a + (int)x == 3 ? 0 : 1; }
