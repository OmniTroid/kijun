// expect: exit 0
// [namespace.udecl]/10, [basic.scope.scope]/6: `using enum E;` in the scope where the unscoped enumeration's
// enumerators are also bound ([dcl.enum]/12) names those same enumerators: one entity, no conflict
enum E { x = 3 };
using enum E;
int main() { enum F { y = 4 }; using enum F; return x == 3 && y == 4 ? 0 : 1; }
