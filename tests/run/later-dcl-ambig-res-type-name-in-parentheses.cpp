// expect: not in the reference yet
// [dcl.ambig.res]/3: in `int f(int(C));` the type name in parentheses is a simple-type-specifier, so the parameter is a
// pointer to function `int(*)(C)`, not `int C`
class C { };
int f(int(C));
int main() { return 0; }
