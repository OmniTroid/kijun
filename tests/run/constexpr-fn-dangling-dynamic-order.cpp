// expect: exit 0
// [basic.start.static]/2: a namespace-scope pointer initialized by a call whose result points to a local of the function
// (not constexpr-referenceable, [expr.const.init]/2, /3) is dynamically initialized, so an earlier dynamic
// initialization reads the null pointer value; and one initialized by a call that writes a global (a modification,
// [expr.const.core]/2) too
int f();
int y = f();
constexpr int* leak() { int x = 1; return &x; }
int* p = leak();
int g = 0;
constexpr int* bump(int* q) { *q = 1; return q; }
int* q = bump(&g);
int f() { return (p != nullptr) + (q != nullptr) * 2; }
int main() { return y + g - 1; }
