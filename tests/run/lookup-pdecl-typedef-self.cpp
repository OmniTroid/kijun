// expect: exit 8
// [basic.scope.pdecl]/1: the locus of a typedef-name is after its declarator, so in `typedef I* I`
// the type is the typedef-name of namespace scope
typedef int I;
int main() { int v = 0; typedef I* I; I p = &v; return sizeof(p); }
