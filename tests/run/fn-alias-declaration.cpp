// expect: exit 0
// [dcl.typedef]/2, [dcl.name]/1 (S93; before, a stop; called ill-formed before S47, "expected ';'", a bug): the
// defining-type-id `int()` of an alias-declaration, a function type
using F = int();
int main() { return 0; }
