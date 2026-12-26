// expect: ill-formed
// [namespace.udecl]/10, [basic.scope.namespace]/1: a later definition of M extends the scope of the
// using-declarator, so the variable x declared there potentially conflicts with N::x, which it names
namespace N { int x; }
namespace M { using N::x; }
namespace M { int x; }
int main() { return 0; }
