// expect: exit 46
// [expr.const.core]/2, [dcl.constexpr]/4: bodies evaluated in the machine's constant mode with every statement form of
// the subset: switch with case, default and break, for with continue and break, while, do, if/else chains, blocks, and a
// local modified by =, compound assignments, ++ and -- (S52); run at run time too
constexpr int sw(int x) { switch (x) { case 1: return 10; case 2: { int y = 3; return y; } default: break; } return -1; }
constexpr int lp(int n) { int s = 0; for (int i = 0; i < n; ++i) { if (i == 2) continue; if (i == 6) break; s += i; } return s; }
constexpr int wh(int n) { int s = 1; while (n-- > 0) s *= 2; return s; }
constexpr int dw(int n) { int s = 0; do { s += n; } while (--n > 0); return s; }
constexpr int ie(int x) { if (x < 0) return -x; else if (x == 0) return 100; else { int r = x; r %= 7; return r; } }
constexpr int ops(int a) { int b = a; b = b + 1; b += 2; b -= 1; b *= 3; b /= 2; b <<= 1; b >>= 1; b |= 8; b &= 15; b ^= 1; ++b; b++; --b; b--; return b; }
static_assert(sw(1) == 10 && sw(2) == 3 && sw(5) == -1);
static_assert(lp(10) == 13);
static_assert(wh(5) == 32);
static_assert(dw(4) == 10);
static_assert(ie(-3) == 3 && ie(0) == 100 && ie(9) == 2);
static_assert(ops(4) == 8);
int main() { return sw(2) + lp(10) + wh(3) + dw(3) + ie(10) + ops(1); }
