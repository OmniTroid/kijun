// expect: not in the reference yet
// [dcl.spec.general]/1: a class defined after static constexpr in a member-declaration
struct O { static constexpr struct S { int a; } s{1}; };
int main() { return O::s.a - 1; }
