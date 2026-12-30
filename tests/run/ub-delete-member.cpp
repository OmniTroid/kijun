// expect: undefined
// [expr.delete]/2 (S63): the operand points to a member of the object created, not to it nor to a base class subobject
struct S { int a, m; };
int main() { S* s = new S; delete &s->m; return 0; }
