// expect: exit 0
// [namespace.qual]/1: N::x is declared only in M, which N nominates: qualified lookup in N, finding
// nothing in N, is that in M; N::y is declared in N and in M, and only N's is found
namespace M { int x = 1; int y = 2; }
namespace N { using namespace M; int y = 3; }
int main() { return N::x == 1 && N::y == 3 ? 0 : 1; }
