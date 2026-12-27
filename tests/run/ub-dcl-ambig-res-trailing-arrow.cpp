// expect: undefined
// [dcl.ambig.res]/1: the potential parameter declaration `B()->C` would have a trailing-return-type and does not start
// with `auto`, so it is no declaration and `S a(B()->C);` is an object declaration (/1's example); its initializer
// `B()->C` is an indirection through the null pointer value `B()` ([expr.ref]/2, [expr.unary.op]/1)
struct S { S(int*) {} };
typedef struct BB { int C[2]; } *B, C;
int main() { S a(B()->C); return 0; }
