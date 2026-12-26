// expect: undefined: a reference used before its initialization is complete [basic.life]/3, /5
// [basic.scope.pdecl]/1: r is declared before its initializer, so `r.a` there names it; the temporary
// r binds ([class.temporary]/6) is initialized first, and r's lifetime begins only when its
// initialization is complete ([basic.life]/3): using it there is undefined (/5: its properties apply
// only during its lifetime). A temporary has no name, so this is the only way to refer to one before its
// constructor begins (MODEL.md 9.1). Before S20 both tools stopped with an internal error. Clang and
// GCC do not diagnose it at run time.
struct S { int a; S(int x) : a(x) {} };
int main() { const S& r = S(r.a); return r.a; }
