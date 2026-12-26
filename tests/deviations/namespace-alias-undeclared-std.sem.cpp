// expect: ill-formed
// [namespace.alias]/1, [basic.lookup.udir]/1, [basic.lookup.general]/1: the qualified-namespace-specifier
// must name a namespace; no namespace std is declared (no header is included)
namespace s = std;
int main() { return 0; }
