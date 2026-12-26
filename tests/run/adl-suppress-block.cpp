// expect: exit 2
// [basic.lookup.argdep]/1: ordinary lookup finds a function declaration that inhabits a block scope,
// so argument-dependent lookup is not performed and N::f is not a candidate
namespace N { struct S { }; int f(S) { return 1; } }
int f(N::S) { return 2; }
int main() {
  int f(N::S);
  N::S s;
  return f(s);
}
