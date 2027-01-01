// expect: exit 6
// [class.base.init]/7, [dcl.init.general]/8 (S83): an array of arrays value-initialized by `m()`, each element of each element
// value-initialized: S's user-provided default constructor runs for every element, in order
int n = 0;
struct S { int x; S() { x = ++n; } };
struct T { S m[2][3]; T() : m() {} };
int main() { T t; return t.m[1][2].x + t.m[0][0].x + n - 7; }
