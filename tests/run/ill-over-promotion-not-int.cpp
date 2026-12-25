// expect: ill-formed
// [conv.prom]/2: short promotes to int only, so short to long and short to unsigned are both
// Conversions ([over.ics.rank]/4)
int f(long) { return 1; }
int f(unsigned) { return 2; }
int main() { short s = 1; return f(s); }
