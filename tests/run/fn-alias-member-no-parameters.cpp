// expect: exit 0
// [dcl.fct]/12's example (S93): `typedef void F(); struct S { const F f; };` declares `void f();`
typedef void F();
struct S { const F f; };
void S::f() { }
int main() { S s; s.f(); return 0; }
