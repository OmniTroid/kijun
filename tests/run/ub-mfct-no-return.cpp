// expect: undefined: flowing off the end of a function that returns a value [stmt.return]/4
// [stmt.return]/4: a member function that returns a value flows off its end
struct S { int f(int a) { if (a) return 1; } }; int main() { S s; return s.f(0); }
