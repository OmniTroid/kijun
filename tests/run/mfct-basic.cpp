// expect: exit 255
// Member functions defined in and outside the class, called with `.` and `->`; implicit
// (*this) for members named in a body, including those declared later ([class.mfct],
// [expr.prim.id.general]/2, [class.mem.general]/10, /11, [class.member.lookup]/3, [expr.call]/7)
struct Counter {
  int get() const { return n + step(); }   // n and step are declared later
  void add(int k) { n += k; }
  int bump();
  int step() const { return delta; }
  int n;
  int delta;
};
int Counter::bump() { add(delta); return n; }   // [basic.scope.class]/1: the class scope after C::
struct Pair { int a, b; int sum() const { return a + b; } int swap() { int t = a; a = b; b = t; return a; } };
int main() {
  int r = 0;
  Counter c = {1, 2};
  if (c.get() == 3) r += 1;
  c.add(4);
  if (c.n == 5) r += 2;
  Counter* p = &c;
  if (p->bump() == 7 && p->n == 7) r += 4;
  if ((*p).get() == 9) r += 8;
  Pair q = {3, 4};
  if (q.swap() == 4 && q.a == 4 && q.b == 3) r += 16;
  Pair arr[2] = {{1, 2}, {5, 6}};
  if (arr[1].sum() == 11 && (arr + 1)->sum() == 11) r += 32;
  if (Pair{20, 22}.sum() == 42) r += 64;             // a prvalue object is materialized
  if ((q.sum)() == 7) r += 128;                     // [expr.ref]/8: a parenthesized operand of a call
  return r;
}
