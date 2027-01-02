// expect: exit 2
// [dcl.fct]/5's example (S93): `void h(int x(const int));` is defined by `void h(int (*)(int)) { }`: the parameter of
// function type is adjusted to a pointer, the const of its own parameter deleted
int r = 0;
void h(int x(const int));
void h(int (*p)(int)) { r = p(1); }
int g(int x) { return x + 1; }
int main() { h(g); return r; }
