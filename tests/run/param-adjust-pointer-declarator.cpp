// expect: exit 10
// [dcl.fct]/5 (S93): the parameters of the function types of pointer declarators (S92), `int (*p)(int a[2])` and `int
// (*q)(int h(int), int)`, adjusted too
int f(int a[2]) { return a[1]; }
int g(int h(int), int v) { return h(v); }
int t(int x) { return x * 4; }
int (*p)(int a[2]) = f;
int (*q)(int h(int), int) = g;
int main() { int x[2] = {5, 6}; return p(x) + q(t, 1); }
