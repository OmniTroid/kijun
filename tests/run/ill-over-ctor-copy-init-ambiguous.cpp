// expect: ill-formed
// [over.match.copy]: copy-initialization from an int chooses among the converting constructors,
// A(long) and A(double), both conversions; neither is better ([over.match.best.general]/3).
struct A { A(long) {} A(double) {} };
int main() { A a = 1; return 0; }
