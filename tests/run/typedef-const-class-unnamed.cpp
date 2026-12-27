// expect: not in the reference yet
// [dcl.typedef]/4: a class defined after another decl-specifier (const) in a typedef declaration
typedef const struct { int a; } CT;
int main() { CT t{1}; return t.a - 1; }
