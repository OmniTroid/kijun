// expect: ill-formed
// [dcl.meaning.general]/3, [basic.scope.scope]/7: A::f, named by the using-declarator in N, is not
// nominable in N (its target scope is A's), so N::f corresponds to no declaration nominable in N
namespace A { int f(); }
namespace N { using A::f; }
int N::f() { return 1; }
int main() { return 0; }
