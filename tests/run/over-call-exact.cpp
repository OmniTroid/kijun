// expect: exit 2
// [over.match.best.general]/2, [over.ics.rank]/4: an exact match beats a floating-integral conversion
int f(int) { return 1; }
int f(double) { return 2; }
int main() { return f(1.0); }
