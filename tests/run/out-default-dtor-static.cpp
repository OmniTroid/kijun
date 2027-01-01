// expect: exit 0
// [basic.start.term]/1, [class.dtor]/13: a static object whose destructor is explicitly defaulted after its first declaration
// is destroyed at termination in the reverse order of construction (S86)
extern "C" int putchar(int);
struct M { char c; ~M() { putchar(c); } };
struct S { M m; ~S(); };
S::~S() = default;
S a{{'a'}};
S b{{'b'}};
int main() { putchar('.'); return 0; }
