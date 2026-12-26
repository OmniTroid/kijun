// expect: ill-formed
// [namespace.def.general]/1: every namespace-definition inhabits a namespace scope, not a class scope
struct C { namespace N { } };
int main() { return 0; }
