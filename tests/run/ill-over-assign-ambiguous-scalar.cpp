// expect: ill-formed
// [over.match.best.general]/3: x = 1 converts int to long or to double, both conversions; neither
// assignment operator is better.
struct X {
  X& operator=(long) { return *this; }
  X& operator=(double) { return *this; }
};
int main() { X x; x = 1; return 0; }
