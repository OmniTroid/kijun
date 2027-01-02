// expect: not in the reference yet: line 3: a parameter of type pointer to or reference to an array is not in the reference yet
// [dcl.fct]/5 (S93): `int a[][3]` is adjusted to a pointer to an array, a declarator the subset does not model
int f(int a[][3]) { return a[1][2]; }
int main() { int x[2][3] = {{1, 2, 3}, {4, 5, 6}}; return f(x) - 6; }
