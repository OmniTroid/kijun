// expect: ill-formed
// [dcl.constexpr]/1: a member function declared constexpr in its class, defined without it
struct S { constexpr int f(); };
int S::f() { return 1; }
int main() { S s; return s.f() - 1; }
