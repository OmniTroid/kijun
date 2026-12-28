// expect: ill-formed
// [dcl.constexpr]/5: the specifier is not part of the type, so the second definition is a redefinition ([basic.def.odr]/2; the example's `bar`)
constexpr int bar(int x, int y) { return x + y + x*y; }
int bar(int x, int y) { return x * 2 + 3 * y; }
int main() { return 0; }
