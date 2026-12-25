// expect: not in the reference yet
// [dcl.fct.default]: a default argument of a member function
struct S { int f(int x = 2) { return x; } };
int main() { S s; return s.f(); }
