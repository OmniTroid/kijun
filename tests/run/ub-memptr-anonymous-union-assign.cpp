// expect: undefined: access to a member of a union that is not its active member [basic.life]/8
// [class.union.general]/5: the set S(E) is empty for `s.*p`, which is not of the form `A.B` or
// `A[B]`, so the assignment creates no union member; storing to `b`, which is not active, modifies an
// object outside its lifetime ([basic.life]/8), unlike `s.b = 2` (union-lifetime.cpp)
struct S { union { int a; int b; }; };
int main() { S s; s.a = 1; int S::* p = &S::b; s.*p = 2; return s.b; }
