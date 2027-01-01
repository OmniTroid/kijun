// expect: exit 3
// [class.base.init]/7, [dcl.init.general]/8 (S83): each element of an array member value-initialized by `m()`: zero-initialized,
// then default-initialized by S's implicitly defined default constructor, which uses the default member initializer of y (before
// S83 zeroed only, exit 0)
struct S { int x; int y = 3; };
struct T { S m[2]; T() : m() {} };
int main() { T t; return t.m[1].x + t.m[1].y; }
