// expect: exit 0
// [class.temporary]/6, [expr.call]/7: a by-value parameter whose reference member binds a temporary: the temporary
// persists for the parameter's lifetime, which the policy ends at the end of the full-expression containing the call
// (S45; before, not in the reference yet)
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
int f(T0 t) { return t.m.v; }
int main() { return f(T0{M{1}}) - 1; }
