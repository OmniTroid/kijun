// expect: exit 5
// [class.ctor.general]/4: a const member of class type is under construction while its own constructor runs, which
// may modify it
struct M { int x; M() : x(1) { x = 5; } };
struct S { const M m; int b; S() : m(), b(0) {} };
int main() { S s; return s.m.x; }
