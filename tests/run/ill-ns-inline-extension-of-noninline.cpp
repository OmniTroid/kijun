// expect: ill-formed
// [namespace.def.general]/4: inline on a namespace-definition that extends a namespace only if the
// definition that first declared it had it
namespace N { int a = 1; }
inline namespace N { int b = 2; }
int main() { return 0; }
