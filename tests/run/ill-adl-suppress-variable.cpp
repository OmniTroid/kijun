// expect: ill-formed
// [basic.lookup.argdep]/1: ordinary lookup finds a declaration that is not of a function, so
// argument-dependent lookup is not performed and f(s) calls a variable of type int
namespace N { struct S { }; int f(S) { return 1; } }
int main() {
  int f = 0;
  N::S s;
  return f(s);
}
