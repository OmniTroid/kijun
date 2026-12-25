// expect: exit 4
// [class.member.lookup]/3: a member type of the derived class hides a data member of the base;
// `A::N` names the data member
struct A { int N = 1; };
struct B : A { typedef int N; N x = 3; int f() { return x + A::N; } };
int main() { B b; return b.f(); }
