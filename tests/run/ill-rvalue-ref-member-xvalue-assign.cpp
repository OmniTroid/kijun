// expect: ill-formed
// [expr.ref]/7, [expr.assign]/1 (S90): a member of an xvalue is an xvalue
struct S { int m; }; S s; S&& f() { return static_cast<S&&>(s); } int main() { f().m = 1; return 0; }
