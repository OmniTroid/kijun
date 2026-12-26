// expect: exit 1
// [basic.scope.scope]/4, [dcl.enum]/12: the same in a block (before S31: "redeclaration of 'E'")
int main() { enum E { F, E }; enum E e = E; return e; }
