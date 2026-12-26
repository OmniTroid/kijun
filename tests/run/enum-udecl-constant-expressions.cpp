// expect: exit 0
// [enum.udecl]/2: the enumerators named are the enumeration's own, in converted constant expressions: an
// enumerator's initializer of another enumeration ([dcl.enum]/5) and case labels ([stmt.switch]/2)
enum class E { a = 3, b = 4 };
using enum E;
enum F { c = (int)a + 1 };
int main() {
  switch (2) { case (int)a: return 1; case 2: break; }
  switch (b) { case a: return 2; case b: break; }
  return c == 4 ? 0 : 1;
}
