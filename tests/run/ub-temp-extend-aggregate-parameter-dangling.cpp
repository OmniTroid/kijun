// expect: undefined
// [class.temporary]/6, [expr.call]/7, [basic.life]/4: the temporary a parameter's reference member binds is destroyed
// with the parameter at the end of the full-expression containing the call; a pointer to it kept past it dangles
// (both compilers' sanitizers report a use after scope)
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
const M* p;
int f(T0 t) { p = &t.m; return 0; }
int main() { f(T0{M{1}}); return p->v; }
