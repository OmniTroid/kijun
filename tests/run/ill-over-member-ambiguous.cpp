// expect: ill-formed
// [over.match.best.general]/3: x.f(1) converts int to long or to double; neither is better.
struct X {
  int f(long) { return 1; }
  int f(double) { return 2; }
};
int main() { X x; return x.f(1); }
