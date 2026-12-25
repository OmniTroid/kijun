// expect: exit 5
// [basic.scope.hiding]/2: an enumerator declared after a class of the same name in the same scope
// hides it; `struct K` still finds the class ([basic.lookup.elab]/1)
struct K { int v = 2; };
enum { K = 3 };
int main() { struct K k; return K + k.v; }
