// expect: exit 0
// [intro.execution]/5, [class.temporary]/4, [except.ctor]/3: the default member initializer's temporary is destroyed at its end, then
// M() throws and k, known to be initialized, is destroyed
extern "C" int putchar(int);
struct S { int v = 1; S() { putchar('c'); } ~S() { putchar('s'); } };
struct M { M() { putchar('X'); throw 1; } };
struct K { ~K() { putchar('k'); } };
struct D { K k; int y = S().v; M m; };
int main() { try { D d; } catch (int) { putchar('\n'); } }
