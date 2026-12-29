// expect: undefined: a non-static member of an object referred to after its destructor finished [class.cdtor]/1
// [basic.start.term]/3, /4, [expr.const.core]/2: d's destructor reads g, an object not usable in constant expressions, so d has
// no constant destruction ([expr.const.defns]/3) and is destroyed in /4's order, before r, constructed first; r's destructor
// then reads a member of d after d's destructor finished.
extern "C" int putchar(int);
int g = 3;
struct D { int v; constexpr ~D() { v = g; } };
struct R { ~R(); };
R r;
D d{5};
R::~R() { putchar('0' + d.v); }
int main() { return 0; }
