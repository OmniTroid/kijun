// expect: ill-formed
// [expr.sizeof]/1: sizeof is not applied to a glvalue that designates a bit-field; [class.union.anon]/1:
// `a`, a member of an anonymous union member, is a bit-field named as a member of S
// ([expr.prim.id.general]/4, unevaluated operand). Both implementations accepted it before S12,
// the entity of a member of an anonymous union member having no width.
struct S { union { int a : 3; }; static int f() { return sizeof(a); } };
int main() { return S::f(); }
