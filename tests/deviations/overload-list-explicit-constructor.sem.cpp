// expect: ill-formed
// [over.ics.list]/7, [over.match.list]/1 (note): the explicit constructor X(int) is chosen for {1}
// when the sequence to X is formed, so f(X) and f(Y) both have user-defined sequences and the call is
// ambiguous
struct X { explicit X(int) {} };
struct Y { Y(int) {} };
int f(X) { return 1; }
int f(Y) { return 2; }
int main() { return f({1}); }
