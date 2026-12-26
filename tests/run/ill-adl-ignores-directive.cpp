// expect: ill-formed
// [basic.lookup.argdep]/4: the associated namespace N is searched, and a search ignores using-directives
// ([basic.lookup.general]/3), so M::f, which only N's using-directive makes usable in N, is not found
namespace M { struct T { }; }
namespace N { struct S { }; using namespace M; }
namespace M { int f(N::S) { return 0; } }
int main() { N::S s; return f(s); }
