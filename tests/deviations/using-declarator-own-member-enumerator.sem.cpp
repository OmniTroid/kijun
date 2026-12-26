// expect: exit 1
// [namespace.udecl]/3, /10, [basic.scope.scope]/6: a member using-declarator naming an enumerator of the class's
// own unscoped member enumeration, whose name is also bound in the class ([dcl.enum]/12): one entity
struct S { enum E { a = 1 }; using E::a; };
int main() { return S::a; }
