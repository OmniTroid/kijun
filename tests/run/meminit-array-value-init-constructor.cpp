// expect: exit 5
// [class.base.init]/7, [dcl.init.general]/8 (S83): a mem-initializer with an empty expression-list value-initializes an array
// member, each element value-initialized: S's user-provided default constructor runs for each (before S83 both tools zeroed the
// array and ran no constructor, exit 0)
struct S { int x; S() { x = 5; } };
struct T { S m[2]; T() : m() {} };
int main() { T t; return t.m[1].x; }
