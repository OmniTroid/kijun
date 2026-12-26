// expect: undefined: a member function called for an object outside its lifetime [basic.life]/7
// [basic.scope.pdecl]/1: the locus of `s` is immediately after its declarator, so `s.f()` in its
// initializer names it ([basic.lookup.unqual]); [basic.life]/7: its storage is obtained but its
// construction, by S's constructor, has not begun: calling a non-static member function of it is
// undefined (MODEL.md 9.1). Clang and GCC do not diagnose it at run time.
struct S { int a; S(int x) : a(x) {} int f() { return 1; } };
int main() { S s(s.f()); return s.a; }
