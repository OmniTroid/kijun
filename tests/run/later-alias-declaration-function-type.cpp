// expect: not in the reference yet
// [dcl.typedef]/2, [dcl.name]/1: the defining-type-id `int()` of an alias-declaration, a function type; before S47 called
// ill-formed ("expected ';'"), a bug
using F = int();
int main() { return 0; }
