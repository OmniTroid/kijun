// expect: ill-formed
// [dcl.constexpr]/1: a member function defined constexpr outside its class, declared without it
struct S { int f(); };
constexpr int S::f() { return 1; }
int main() { S s; return s.f() - 1; }
