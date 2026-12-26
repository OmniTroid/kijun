// expect: exit 5
// [dcl.meaning.general]/3, [basic.scope.scope]/7: a function of N's inline namespace is nominable in N,
// so N::f defines it; its target scope is I's
namespace N { inline namespace I { int f(); } }
int N::f() { return 5; }
int main() { return N::I::f(); }
