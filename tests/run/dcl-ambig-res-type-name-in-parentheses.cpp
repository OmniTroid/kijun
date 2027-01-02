// expect: exit 0
// [dcl.ambig.res]/3 (S93; before, a stop): in `int f(int(C));` the type name in parentheses is a simple-type-specifier,
// so the parameter is a pointer to function `int(*)(C)`, not `int C`
class C { };
int f(int(C));
int main() { return 0; }
