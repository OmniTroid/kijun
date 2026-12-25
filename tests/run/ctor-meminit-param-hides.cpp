// expect: exit 9
// [class.base.init]/2: the lookup of a mem-initializer-id ignores the constructor's parameter scope,
// so `x` names the member x, which the parameter x hides in the expression-list and the body
// ([basic.scope.hiding]/1)
struct S { int x; int y; S(int x, int y) : x(x + 1), y(x) { y = 0; } };
int main() { S s(4, 7); return s.x + s.y; }
