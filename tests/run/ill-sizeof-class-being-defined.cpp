// expect: ill-formed
// [expr.sizeof]/1: not an expression of incomplete type; S is incomplete in its member-specification
// outside its complete-class contexts ([class.mem.general]/11)
struct S { int a; static S s; static const int n = sizeof(s); };
int main() { return S::n; }
