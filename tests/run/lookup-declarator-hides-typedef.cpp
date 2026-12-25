// expect: exit 3
// [basic.scope.pdecl]/1: in `T T = 3, U = T` the variable `T` is declared after its declarator, so
// the second initializer names it
typedef int T;
int main() { T T = 3, U = T; return U; }
