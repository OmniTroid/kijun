// expect: exit 21
// [over.ics.rank]/2.1: a standard conversion sequence beats a user-defined one ([over.ics.user]), here
// through the converting constructor X(int)
struct X { X(int v) : v(v) {} int v; };
int f(X) { return 1; }
int f(long) { return 2; }
int g(X x) { return x.v; }
int g(const char*) { return 0; }
int main() { return f(1) * 10 + g(1); }
