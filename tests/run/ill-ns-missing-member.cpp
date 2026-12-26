// expect: ill-formed
// [namespace.qual], [basic.lookup.general]/1: N::y finds no declaration
namespace N { int x = 1; }
int main() { return N::y; }
