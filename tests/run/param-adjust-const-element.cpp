// expect: exit 1
// [dcl.fct]/5, [basic.type.qualifier]/3 (S93): `const int a[3]` is adjusted to `const int*`, a pointer that is not const
// itself, so `a = nullptr` assigns it
int f(const int a[3]) { a = nullptr; return a == nullptr; }
int main() { int x[3] = {3, 4, 5}; return f(x); }
