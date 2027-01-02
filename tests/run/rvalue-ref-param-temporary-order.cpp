// expect: exit 4
// [class.temporary]/6's first exception, [expr.call]/7 (S90): a temporary bound to a reference parameter persists until the
// end of the full-expression containing the call, also for an rvalue reference parameter
extern "C" int putchar(int);
struct S { int v; ~S() { putchar(83); } };
int g(S&& s) { putchar(71); return s.v; }
int main() { int r = (g(S{4}), putchar(65), g(S{4})); putchar(69); return r; }
