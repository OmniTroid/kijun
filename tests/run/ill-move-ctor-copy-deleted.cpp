// expect: ill-formed
// [class.copy.ctor]/6 (S91): a class that declares a move constructor has its implicitly declared copy constructor defined as
// deleted, so copying an lvalue selects a deleted function
struct S { int v = 1; S() {} S(S&& o) : v(o.v) {} };
int main() { S a; S b = a; return b.v; }
