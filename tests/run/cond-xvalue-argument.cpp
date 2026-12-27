// expect: exit 1
// [expr.cond]/5: an xvalue of type int binds a reference parameter directly; the temporary lives until the end of the
// full-expression containing the call ([class.temporary]/4)
extern "C" int putchar(int);
struct S { int v; ~S() { putchar(48 + v); } };
int g = 1;
int f(const int& x) { putchar('f'); return x; }
int main() { int a = f(g ? S{1}.v : S{2}.v); putchar('|'); putchar('\n'); return a; }
