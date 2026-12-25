// expect: exit 6
// [basic.scope.hiding]/2: a variable declared with the class's definition hides the class
struct S { int v = 6; } S;
int main() { return S.v; }
