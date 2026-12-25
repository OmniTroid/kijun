// expect: exit 12
// [over.ics.rank]/2.1: a standard conversion sequence (`X(long)`) is better than a user-defined one
// through `Y(int)` (`X(Y)`); with only the latter, direct-initialization uses it ([over.match.ctor],
// user-defined conversions allowed for its argument, [over.best.ics.general]/4).
struct Y { int v; Y(int x) : v(x) {} };
struct X {
  int k;
  X(Y y) : k(y.v) {}
  X(long) : k(2) {}
};
struct Z {
  int k;
  Z(Y y) : k(y.v) {}
};
int main() {
  X x(1);
  Z z(10);
  return x.k + z.k;
}
