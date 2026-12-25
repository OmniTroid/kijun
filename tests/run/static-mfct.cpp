// expect: exit 27
// [class.static.mfct]: a static member function has no `this`; it is called as C::f(), as a
// member of an object, whose object expression is evaluated ([class.static.general]/1), and
// unqualified in the class; it may be defined outside the class and name private static
// members ([class.access.general]/1).
extern "C" int putchar(int);
class Counter {
  static int total;
  int own;
public:
  Counter(int v) : own(v) { total += v; }
  static int sum() { return total; }
  static int twice(int x);
  int both() const { return own + sum(); }
  static int fact(int n) { return n <= 1 ? 1 : n * Counter::fact(n - 1); }
};
int Counter::total = 0;
int Counter::twice(int x) { return 2 * x + total * 0; }
Counter& pick(Counter& c) { putchar('p'); return c; }
int main() {
  Counter a(2), b(3);
  int s = pick(a).sum();
  putchar('\n');
  return s + Counter::twice(4) + a.both() + Counter::fact(3) - 6 + b.sum() - 3 + 5;
}
