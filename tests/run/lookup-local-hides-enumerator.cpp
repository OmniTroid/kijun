// expect: exit 10
// [basic.scope.hiding]/1, [dcl.enum]/12: a local variable hides an enumerator of an unscoped
// enumeration; a scoped enumeration's enumerators are not in the enclosing scope
enum E { a, b };
enum class K { x = 1 };
int main() { int a = 5; int x = 3; return a + b + x + (int)K::x; }
