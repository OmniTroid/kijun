// expect: exit 4
// [class.pre]/3, [basic.scope.scope]/7: a class of N's inline namespace is nominable in N, so struct
// N::S defines it
namespace N { inline namespace I { struct S; } }
struct N::S { int v = 4; };
int main() { N::I::S s; return s.v; }
