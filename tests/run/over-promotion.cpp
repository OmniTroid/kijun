// expect: exit 111
// [over.ics.rank]/4, [over.ics.scs]/3: an integral promotion ([conv.prom]) beats an integral
// conversion, and the floating-point promotion ([conv.fpprom]) a floating-point conversion; bool
// promotes to int (/7)
int f(int) { return 1; }
int f(long) { return 2; }
int g(double) { return 10; }
int g(long double) { return 20; }
int h(int) { return 100; }
int h(unsigned) { return 200; }
int main() {
  char c = 'a';
  short s = 1;
  float x = 1.5f;
  return f(c) + (f(s) - 1) + g(x) + h(true);
}
