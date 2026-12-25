// expect: ill-formed
// [class.access.base]/5: `s.x` in the definition of S names the private member `x` of its base B,
// not accessible as a member of S ([expr.ref]/5 allows the access itself; Clang rejects it there
// already, catalogue `member-access-in-class-definition`)
struct B { private: int x; };
struct S : B { static S s; static const int n = sizeof(s.x); };
int main() { return S::n; }
