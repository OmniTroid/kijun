// expect: exit 9
// [basic.start.static]/2, [expr.const.init]/4, /5 (its rss): a block variable of reference type with static storage duration
// bound to an object with static storage duration is constant-initialized, so it is initialized before control first passes
// through its declaration; a jump past the declaration ([stmt.dcl]/2 is about automatic variables only) reads it, in an
// earlier dynamic initialization; a constant-initialized int too (before S59 the reference called the jump ill-formed)
int g = 5;
int f(int k) {
  switch (k) {
  case 0:
    static int& r = g;
    static int i = 4;
    return 0;
  case 1:
    return r + i;
  }
  return 1;
}
int y = f(1);
int main() { return y; }
