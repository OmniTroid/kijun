// the control for probe 1: with unsigned char both compilers accept (with and without -funsigned-char)
struct P { char a; short b; };
struct Q { unsigned char c[4]; };
constexpr int f() { Q q = __builtin_bit_cast(Q, P{1, 2}); (void)q; return 1; }
static_assert(f() == 1);
int main() { return 0; }
