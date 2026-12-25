// expect: ill-formed
// [class.union.anon]/1, [class.access.general]/1: a member of a private anonymous union member has the
// access of that member's member-declaration, so `&S::a` outside S is ill-formed
class S { union { int a; int b; }; public: S() : a(0) {} };
int main() { int S::* p = &S::a; return 0; }
