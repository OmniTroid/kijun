// expect: ill-formed
// [over.ics.rank]/3.3: user-defined conversion sequences with different constructors are
// indistinguishable
struct X { X(int) {} };
struct Y { Y(int) {} };
int f(X) { return 1; }
int f(Y) { return 2; }
int main() { return f(1); }
