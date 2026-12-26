// expect: exit 0
// [namespace.udecl]/13, [over.match.copy], [over.ics.user]: an argument of type D and a returned D
// copy-initialized from an int by the inherited converting constructor
struct B { int v; B(int x) : v(x) { } };
struct D : B { using B::B; };
int f(D d) { return d.v; }
D g() { return 7; }
int main() { return f(3) == 3 && g().v == 7 ? 0 : 1; }
