// expect: ill-formed
// [namespace.def.general]/1: every namespace-definition inhabits a namespace scope, not a block scope
int main() { namespace N { } return 0; }
