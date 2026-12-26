// expect: ill-formed
// [using.headers]/3; [namespace.def.general]/1: the header's namespace-definition in a block scope
void f() {
#include <typeinfo>
}
int main() { return 0; }
