// expect: not in the reference yet
// [dcl.init.general]/16.6.2.2, [class.temporary]/6: a parenthesized aggregate initialization, whose temporaries a
// reference element binds persist only until the end of the full-expression
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
int main() { T0 t(M{1}); return 0; }
