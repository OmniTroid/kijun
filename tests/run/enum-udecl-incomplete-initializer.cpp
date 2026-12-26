// expect: exit 0
// [enum.udecl]/2: an enumerator whose initializer names another of its enumeration, named after the closing
// brace with the enumeration's type ([dcl.enum]/5)
enum class E { a = 1, b = a + 1 };
using enum E;
int main() { return (int)b == 2 ? 0 : 1; }
