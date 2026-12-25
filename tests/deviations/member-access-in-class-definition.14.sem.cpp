// expect: exit 3
// [expr.ref]/2, /5: `s.k` names the static member `k` in the definition of S; the object expression is
// a discarded-value expression, and `s.k` is a constant expression ([expr.const.core]/2)
struct S { static const int k = 3; static S s; static const int n = s.k; };
int main() { return S::n; }
