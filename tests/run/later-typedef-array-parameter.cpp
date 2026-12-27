// expect: not in the reference yet
// [dcl.fct]/5: a parameter of array type through a typedef-name is adjusted to a pointer, as a spelled one
// (`int a[2]`), which stops; was taken as an unadjusted array parameter before S39
typedef int A[2];
int f(A a) { return a[1]; }
int main() { int z[2] = {1, 2}; return f(z) - 2; }
