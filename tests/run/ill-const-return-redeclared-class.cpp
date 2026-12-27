// expect: ill-formed
// [dcl.fct]/1, [basic.link]/11: `CS f();` and `S f()` with `typedef const S CS;`; was accepted before S39
struct S { int a; };
typedef const S CS;
CS f();
S f() { return S{1}; }
int main() { return f().a; }
