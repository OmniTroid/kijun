// expect: ill-formed
// [basic.scope.scope]/6, [namespace.def.general]/2: the lookup of N finds the variable, not a
// namespace-definition, so the definition introduces N, which conflicts with it
int N = 1;
namespace N { }
int main() { return 0; }
