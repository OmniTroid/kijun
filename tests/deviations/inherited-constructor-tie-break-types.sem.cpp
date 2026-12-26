// expect: ill-formed
// [over.match.best.general]/2, /3: D(long) and the inherited B(short) for an int are both conversions, and the
// tie-breaker between a constructor of a class and one of its base class needs parameters of the same type
struct B { int a; B(short) : a(1) { } };
struct D : B { using B::B; D(long) : B(0) { a = 2; } };
int main() { D d(1); return d.a; }
