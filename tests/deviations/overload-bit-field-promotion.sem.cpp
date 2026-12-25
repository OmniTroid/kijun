// expect: exit 1
// [conv.prom]/5, [over.ics.rank]/4: the converted bit-field promotes to int, a Promotion, which beats
// the Conversion to long long
struct S { long x : 3; } s;
int f(int) { return 1; }
int f(long long) { return 2; }
int main() { return f(s.x); }
