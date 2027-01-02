// expect: exit 12
// [dcl.fct]/5 (S93): a parameter whose type is a function type through a typedef-name, `F h`, is adjusted to a pointer
// to function
typedef int F(int);
int g(int x) { return x * 2; }
void f(F h, int* out) { *out = h(3); }
int main() { int r = 0; f(g, &r); int s = 0; f(&g, &s); return r + s; }
