// expect: exit 21
// [class.member.lookup]/3: a data member of the derived class hides the base class's member type of
// the same name; `A::N` still names the type
struct A { struct N { int v = 1; }; };
struct B : A { int N = 2; int f() { A::N n; return N * 10 + n.v; } };
int main() { B b; return b.f(); }
