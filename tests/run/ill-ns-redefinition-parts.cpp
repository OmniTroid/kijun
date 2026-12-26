// expect: ill-formed
// [basic.def.odr]/1, [basic.scope.namespace]/1: two definitions of one variable in two parts of N, which
// are one scope
namespace N { int x = 1; }
namespace N { int x = 2; }
int main() { return N::x; }
