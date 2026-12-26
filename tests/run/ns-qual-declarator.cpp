// expect: exit 0
// [dcl.meaning.general]/3: a qualified declarator-id redeclares a member of the namespace it
// nominates, declared before (a function; a variable's declaration before its definition needs extern); [basic.scope.namespace]/1: the portion after the declarator-id is in
// that namespace's scope, so its names are found there first
int k = 100;
namespace N {
  int k = 1;
  struct S { int a = 2; };
  int f(S);
  struct H { static int v; };
  int w = 3;
}
int N::f(S s) { return s.a + k; }       // N::S, N::k
int N::H::v = k + w;                    // N::k, N::w
int main() {
  N::S s;
  if (N::f(s) != 3) return 1;
  if (N::H::v != 4) return 2;
  return 0;
}
