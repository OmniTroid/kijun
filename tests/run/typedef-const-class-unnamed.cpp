// expect: exit 0
// [dcl.typedef]/4, [dcl.type.cv]/1: an unnamed class defined after another decl-specifier (`const`) in a
// typedef declaration (was `later-typedef-const-class.cpp` before S39): its typedef-name is of type
// `const C`, its object const
typedef const struct { int a; } CT;
int main() { CT t{1}; return t.a - 1; }
