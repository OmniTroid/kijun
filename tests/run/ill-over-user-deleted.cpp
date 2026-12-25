// expect: ill-formed
// [over.best.ics.general]/2 (note): whether a function is deleted does not affect the sequence, so
// X(int) = delete still gives a user-defined conversion sequence and the call is ambiguous
struct X { X(int) = delete; };
struct Y { Y(int) {} };
int f(X) { return 1; }
int f(Y) { return 2; }
int main() { return f(1); }
