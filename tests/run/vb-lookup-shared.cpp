// expect: exit 6
// [class.member.lookup]/8 (its example): a non-static member of a common virtual base class, a static
// member and an enumerator are found once
struct V { int v; };
struct A { int a; static int s; enum { e }; };
int A::s = 3;
struct B : A, virtual V { };
struct C : A, virtual V { };
struct D : B, C { };
int main() { D d; D* pd = &d; pd->v = 1; pd->v++; pd->s++; int i = pd->e; return pd->v + pd->s + i; }
