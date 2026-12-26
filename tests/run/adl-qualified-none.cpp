// expect: exit 2
// [basic.lookup.argdep]/1: only an unqualified-id: N2::g(s) finds only N2::g, not N::g
namespace N { struct S { }; int g(S) { return 1; } }
namespace N2 { int g(N::S) { return 2; } }
int main() { N::S s; return N2::g(s); }
