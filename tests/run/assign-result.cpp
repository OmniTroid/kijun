// expect: exit 38
// [over.assign], [expr.call]/15: the result of `x = y` for a class is the result of the
// operator function called: void, a prvalue of a class returned by value, or an int
extern "C" int putchar(int);
struct V { int n; void operator=(const V& o) { n = o.n * 2; } };
struct P {
  int n;
  P operator=(const P& o) { n = o.n; return P{n + 1}; }
  int operator=(int x) { n = x; return x * 3; }
};
int main() {
  V a{1}, b{4};
  a = b;
  P p{0}, q{9};
  P t = (p = q);
  int k = (p = 3);
  return a.n + t.n + k + p.n - 3 + 11;
}
