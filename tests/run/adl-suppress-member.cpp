// expect: exit 2
// [basic.lookup.argdep]/1: from a member function, ordinary lookup finds the member f, a declaration
// of a class member, so argument-dependent lookup is not performed: N::f is not a candidate
namespace N { struct S { }; int f(S) { return 1; } }
struct C {
  int f(N::S) { return 2; }
  int g() { N::S s; return f(s); }
};
int main() { C c; return c.g(); }
