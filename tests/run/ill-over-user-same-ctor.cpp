// expect: ill-formed
// [over.ics.rank]/3.3: two user-defined sequences with the same constructor compare by their second
// standard conversion sequences, the identity for X and for const X&, which no rule of /3.2 tells
// apart (/3.2.6 needs two reference bindings)
struct X { X(int) {} };
int f(X) { return 1; }
int f(const X&) { return 2; }
int main() { return f(1); }
