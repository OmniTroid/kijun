// expect: exit 3
// [expr.delete] (S63): `delete this` in a member function of the object a new-expression created
extern "C" int putchar(int);
struct S { int v; void kill() { delete this; } ~S() { putchar('d'); } };
int main() { S* p = new S{3}; int r = p->v; p->kill(); return r; }
