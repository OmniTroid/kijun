// expect: exit 7
// [expr.ref]/5, /8: `&s.a` in an inline static data member's initializer points to the const member
// of `S::s`, constant-initialized before ([basic.start.static]/2)
struct S { const int a; static S s; static const int n = sizeof(s.a); static inline const int* q = &s.a; };
S S::s = {3};
int main() { return *S::q + S::n; }
