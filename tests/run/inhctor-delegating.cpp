// expect: exit 0
// [class.base.init]/6: a delegating constructor of D whose target constructor is the inherited B(int); D's
// body runs after the initialization by it is complete
extern "C" int putchar(int);
struct B { int v; B(int x) : v(x) { putchar('b'); } };
struct M { M() { putchar('m'); } };
struct D : B { using B::B; M m; D() : D(4) { putchar('d'); v += 1; } };
int main() { D d; putchar('\n'); return d.v - 5; }
