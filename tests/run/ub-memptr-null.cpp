// expect: undefined: a pointer to member that is the null member pointer value [expr.mptr.oper]/6
// [expr.mptr.oper]/6: the null member pointer value
struct S { int a; }; int main() { S s{1}; int S::* p = nullptr; return s.*p; }
