// expect: ill-formed
// [dcl.constexpr]/6: the members of a constexpr object are const
struct S { int a; };
int main() { constexpr S s{1}; s.a = 2; return 0; }
