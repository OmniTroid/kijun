// expect: undefined
// [expr.delete]/2 (S64): the operand points to the first element of a member array of an object a non-array new-expression
// created
struct S { int a[2]; };
int main() { S* s = new S; int* q = s->a; delete[] q; return 0; }
