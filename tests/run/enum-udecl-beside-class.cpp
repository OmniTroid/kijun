// expect: exit 0
// [basic.scope.scope]/4: an enumerator does not correspond to a class of its name; the class is hidden
// ([basic.lookup.general]/4) and found by an elaborated-type-specifier, in either order
enum class E { a = 2 };
struct a { int v; };
using enum E;
enum class F { b = 3 };
using enum F;
struct b { int v; };
int main() { struct a s{1}; struct b t{0}; return (int)a + s.v + t.v == 3 && (int)b == 3 ? 0 : 1; }
