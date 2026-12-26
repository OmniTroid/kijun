// expect: exit 7
// [dcl.type.elab]/2, [basic.scope.scope]/4, [class.name]/2 (note): `struct S;` after `int S` redeclares the
// class S of the scope, which the variable hides; `struct x;` after `int x` declares a class, and its
// definition after `struct x;` and after another variable defines that class
struct S { int a = 2; };
int S = 1;
struct S;
struct S s;
int x = 3;
struct x;
struct x* p;
struct x { int v; };
int main() { struct x t{1}; p = &t; return S + s.a + x + p->v; }
