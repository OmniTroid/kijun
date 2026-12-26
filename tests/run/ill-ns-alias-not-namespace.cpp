// expect: ill-formed
// [namespace.alias]/1, [basic.lookup.udir]/1: the qualified-namespace-specifier must name a namespace;
// only namespace names are considered, and S is a class
struct S { };
namespace X = S;
int main() { return 0; }
