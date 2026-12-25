// expect: ill-formed
// [over.match.best.general]/3: X(long, int) and X(int, long) each have one better conversion
// sequence for X(1, 1); neither is better, so the initialization is ambiguous.
struct X {
  X(long, int) {}
  X(int, long) {}
};
int main() { X x(1, 1); return 0; }
