// expect: ill-formed: line 4
// [dcl.fct]/5, [basic.def.odr]/1 (S93): `void f(int a[2])` and `void f(int* a)` are one function, defined twice
void f(int a[2]) { a[0] = 1; }
void f(int* a) { a[0] = 2; }
int main() { return 0; }
