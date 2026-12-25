// expect: ill-formed
// [basic.scope.pdecl]/1, [class.member.lookup]/3: a bit-field's width precedes the end of its
// member-declarator, so `S::b` in its own width finds no member declared before that point
struct S { int a; int b : sizeof(S::b); };
int main() { return sizeof(S); }
