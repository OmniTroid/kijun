// expect: exit 1
// [class.base.init]/7, [dcl.init.general]/8 (S83): the elements of an array member of a polymorphic class value-initialized by
// `m()`, each constructed by S's implicitly defined default constructor, which records its dynamic type; before S83 the array was
// zeroed only and the virtual call was called undefined ([basic.life]/7)
struct S { int x; virtual int f() { return 1; } };
struct T { S m[2]; T() : m() {} };
int main() { T t; return t.m[1].x + t.m[1].f(); }
