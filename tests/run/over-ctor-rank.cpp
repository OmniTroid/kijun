// expect: exit 107
// [over.match.ctor]/1, [over.match.best.general]/2: direct-initialization chooses among all the
// constructors by the implicit conversion sequences of the arguments ([over.ics.rank]/3.2.2): an
// exact match over a promotion over a conversion.
struct X {
  int k;
  X(int) : k(1) {}
  X(double) : k(2) {}
  X(long, int) : k(3) {}
  X(int, long) : k(4) {}
};
int main() {
  X a(1);         // X(int), exact
  X b(1.0f);      // X(double), a promotion
  X c('c');       // X(int), a promotion
  X d(1L, 2);     // X(long, int)
  X e(1, 2L);     // X(int, long)
  X f{2.5};       // [over.match.list]: X(double)
  return a.k + b.k * 10 + c.k + (e.k - d.k) * 25 + f.k * 30;
}
