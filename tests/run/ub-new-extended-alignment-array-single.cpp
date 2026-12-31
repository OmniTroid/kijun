// expect: undefined: a single-object delete expression whose operand is a pointer value that resulted from an array new-expression, not from a non-array new-expression [expr.delete]/2
// [expr.delete]/2 (S78): the operand of a single-object delete expression resulted from an array new-expression of elements
// with new-extended alignment
struct alignas(64) S { int v = 1; };
int main() { S* p = new S[2]; delete p; }
