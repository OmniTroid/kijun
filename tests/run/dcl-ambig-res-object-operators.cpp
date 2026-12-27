// expect: exit 0
// [dcl.ambig.res]/1: after `int(a)` an operator (`+`) or a second argument that no parameter-declaration can be makes the
// parenthesized list an expression-list ([dcl.init.general]/1): `S x(int(a) + 1);` and `S y(int(a), 5);` are objects
struct S { int v; S(int x) : v(x) {} S(int x, int y) : v(x * 10 + y) {} };
int main() { int a = 2; S x(int(a) + 1); S y(int(a), 5); return x.v == 3 && y.v == 25 ? 0 : 1; }
