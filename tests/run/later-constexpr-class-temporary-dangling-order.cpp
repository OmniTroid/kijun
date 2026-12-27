// expect: not in the reference yet
// [basic.start.static]/2, [expr.const.init]/4: whether `p`'s initialization is constant initialization depends on the
// storage duration of the temporary it points into (CWG1634; MODEL.md 9.2 [I]); Clang and GCC initialize it
// dynamically
struct S { int v; };
int f();
int y = f();
const int* p = &static_cast<const S&>(S{1}).v;
int f() { return p != 0; }
int main() { return y; }
