// expect: exit 0
// [dcl.fct]/5 (S93; before, a stop): a parameter of array type through a typedef-name is adjusted to a pointer, as a
// spelled one
typedef int A[2];
int f(A a) { return a[1]; }
int main() { int z[2] = {1, 2}; return f(z) - 2; }
