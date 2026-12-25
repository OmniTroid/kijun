// expect: ill-formed
// [expr.mptr.oper]/5: a member of a const object is const
struct S { int a; }; int main() { const S s{}; int S::* p = &S::a; s.*p = 1; return 0; }
