// expect: ill-formed
// [dcl.meaning.general]/3: the declarator of N::f corresponds to no declaration nominable in N
// ([basic.scope.scope]/7): M's f is not nominable in N, though N's using-directive makes it found
namespace M { int f(); }
namespace N { using namespace M; }
int N::f() { return 1; }
int main() { return 0; }
