// expect: exit 4
// [dcl.fct]/5, [dcl.array]/7 (S93): a parameter declared with an omitted bound, `int a[]`, adjusted to a pointer, which
// `++a` increments
int f(int a[]) { ++a; return a[0]; }
int main() { int x[2] = {3, 4}; return f(x); }
