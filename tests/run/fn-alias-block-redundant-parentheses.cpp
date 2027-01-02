// expect: exit 0
// [stmt.ambig]/1, [dcl.meaning.general] (S93): `F(g);` at block scope is a declaration of a function `g` of type `F`, in
// redundant parentheses
typedef int F(int);
int g(int x) { return x; }
int main() { F(g); return 0; }
