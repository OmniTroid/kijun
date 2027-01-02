// expect: exit 7
// [dcl.fct]/5, [basic.scope.scope]/4 (S93): `void f(int*);`, `void f(int a[5]);` and `void f(int a[2]);` have one
// parameter-type-list and declare one function, which `void f(int a[3]) { }` defines
void f(int*);
void f(int a[5]);
void f(int a[2]);
void f(int a[3]) { a[0] = 7; }
int main() { int x[1]; f(x); return x[0]; }
