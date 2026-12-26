// expect: ill-formed
// [basic.scope.scope]/6, example: namespace B { } after the alias B of A: the lookup of
// [namespace.def.general]/2 finds an alias, not a namespace-definition, and the definition's B would
// be another entity
namespace A { }
namespace B = A;
namespace B { }
int main() { return 0; }
