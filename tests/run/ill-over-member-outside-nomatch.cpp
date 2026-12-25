// expect: ill-formed
// [dcl.meaning.general]/3: the definition of X::f() const matches no declared member.
struct X { int f(); int f(int); };
int X::f() const { return 1; }
int main() { return 0; }
