// expect: ill-formed
// [over.ics.ref]/4 (example): binding int& to an int bit-field forms an Exact Match, so f(int&) is
// selected, and the binding is then ill-formed ([dcl.init.ref]/5.1, [class.bit]/3)
struct S { int x : 3; } s;
int f(int&) { return 1; }
int f(long) { return 2; }
int main() { return f(s.x); }
