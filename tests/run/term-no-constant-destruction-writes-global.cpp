// expect: exit 0
// [basic.start.term]/3, /4, [expr.const.core]/2: a destructor that modifies an object whose lifetime did not begin within the
// hypothetical destruction (g), or that calls a non-constexpr function (putchar), or that reads an object not usable in
// constant expressions (h), gives its object no constant destruction ([expr.const.defns]/3), so it is destroyed in /4's
// order, before r, which was constructed first: r's destructor prints the value d's destructor wrote, after the output of
// e's and f's destructors.
extern "C" int putchar(int);
int g = 1;
int h = 1;
struct D { int v; constexpr ~D() { g = 2; v = 0; } };
struct E { int v; constexpr ~E() { putchar('e'); } };
struct F { int v; constexpr ~F() { if (h) putchar('f'); } };
struct R { ~R() { putchar('0' + g); } };
R r;
D d{5};
E e{6};
F f{7};
int main() { return 0; }
