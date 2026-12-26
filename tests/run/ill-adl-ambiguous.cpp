// expect: ill-formed
// [basic.lookup.argdep]/4, [over.match.best.general]/2: ::f and N::f, found by ordinary and
// argument-dependent lookup, are equally good for the argument: the call is ambiguous
namespace N { struct S { }; int f(S) { return 1; } }
int f(N::S) { return 2; }
int main() { N::S s; return f(s); }
