// expect: ill-formed
// [over.ics.rank]/4, [over.match.best.general]/3: int to long and int to double are both
// Conversions and no rule of /4 tells them apart
int f(long) { return 1; }
int f(double) { return 2; }
int main() { return f(1); }
