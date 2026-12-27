// expect: not in the reference yet
// [dcl.typedef]/2: a named class defined in an alias-declaration
using U = struct S { int b; };
int main() { S s{1}; U u = s; return u.b - 1; }
