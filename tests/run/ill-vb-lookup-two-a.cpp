// expect: ill-formed
// [class.member.lookup]/8 (its example): pd->a is ambiguous, two A subobjects ([expr.ref]/9)
struct V { int v; };
struct A { int a; static int s; enum { e }; };
struct B : A, virtual V { };
struct C : A, virtual V { };
struct D : B, C { };
int main() { D d; D* pd = &d; pd->a++; return 0; }
