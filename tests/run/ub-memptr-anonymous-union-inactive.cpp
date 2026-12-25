// expect: undefined: access to a member of a union that is not its active member [basic.life]/8
// [expr.mptr.oper]/2, [basic.life]/8: `s.*p` designates the member `b` of the anonymous union member,
// which is not active; reading it accesses an object outside its lifetime
struct S { union { int a; int b; }; };
int main() { S s; s.a = 1; int S::* p = &S::b; return s.*p; }
