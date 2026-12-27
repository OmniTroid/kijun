// expect: not in the reference yet
// [dcl.typedef]/2, /4: an unnamed class defined in an alias-declaration: whether the alias is its typedef name
// for linkage purposes is unsettled (MODEL.md 14 [I]); Clang names it by the alias (1U), GCC not (8._anon_3)
using U = struct { int b; };
int main() { U u{1}; return u.b - 1; }
