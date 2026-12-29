// expect: exit 3
// [class.default.ctor]/3, [stmt.dcl]/2 (S60): the default-initialization of such a class by its trivial default
// constructor is vacuous, so a jump may pass it (before S60 the subset called the jump ill-formed)
struct S { S() : v(1) {} int v; };
struct X { union { S s; int i; }; };
int f(int c) { switch (c) { case 0: X x; x.i = 2; return x.i; case 1: return 3; } return 0; }
int main() { return f(1); }
