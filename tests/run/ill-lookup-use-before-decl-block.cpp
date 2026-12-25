// expect: ill-formed
// [basic.lookup.general]/2, [basic.scope.pdecl]/1: a name used in a block before its declaration
// there is not found
int main() { x = 1; int x; return 0; }
