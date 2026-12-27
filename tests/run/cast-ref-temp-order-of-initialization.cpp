// expect: exit 2
// [basic.start.static]/2: a reference bound by a static_cast to a temporary initialized by a constant is constant
// initialization, before the dynamic initialization of a, so b reads 2 although it is defined after r
extern "C" int putchar(int);
int f() { putchar('f'); return 1; }
int a = f();
const int& r = static_cast<const int&>(2);
int b = r;
int main() { putchar('\n'); return b; }
