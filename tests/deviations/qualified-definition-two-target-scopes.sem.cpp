// expect: ill-formed
// [dcl.meaning.general]/3: the declarator of N::f corresponds to N::f(int) and to N::I::f(int), both
// nominable in N ([basic.scope.scope]/7), which do not have the same target scope
namespace N {
  int f(int);
  inline namespace I { int f(int); }
}
int N::f(int) { return 1; }
int main() { return 0; }
