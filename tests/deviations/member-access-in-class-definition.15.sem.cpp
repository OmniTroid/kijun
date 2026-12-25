// expect: exit 4
// [expr.ref]/5, [class.access.base]/5: the private member `a`, named in a member of its own class
class S { int a; static S s; public: static const int n = sizeof(s.a); };
int main() { return S::n; }
