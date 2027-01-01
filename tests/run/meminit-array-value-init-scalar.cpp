// expect: exit 0
// [class.base.init]/7, [dcl.init.general]/8: an array of scalars value-initialized by `m()`, each element zero-initialized
struct T { int m[3]; T() : m() {} };
int main() { T t; return t.m[0] + t.m[1] + t.m[2]; }
