// expect: ill-formed
// [basic.lookup.argdep]/4: the search in an associated namespace is from the point of the call
// ([basic.lookup.general]/3), so it does not find N::f declared after it
namespace N { struct S { }; }
int g() { N::S s; return f(s); }
namespace N { int f(S) { return 1; } }
int main() { return g(); }
