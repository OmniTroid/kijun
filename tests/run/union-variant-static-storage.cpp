// expect: exit 7
// [class.dtor]/13, [basic.start.term]/1 (S60): a namespace-scope union and a block variable with static storage duration of a
// union whose variant member has a user-provided destructor: at termination their destructors run and destroy no member
extern "C" int putchar(int);
struct S { S() : v(3) { putchar('S'); } ~S() { putchar('~'); } int v; };
union U { S s; int i; U() : s() {} ~U() { putchar('u'); } };
U g;
int f() { static U b; return b.s.v; }
int main() { return g.s.v + f() + 1; }
