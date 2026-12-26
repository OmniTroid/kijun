// expect: ill-formed
// [basic.lookup.udir]/1: the lookup of the namespace-name of a using-directive considers only
// namespace names; S is a class
struct S { };
using namespace S;
int main() { return 0; }
