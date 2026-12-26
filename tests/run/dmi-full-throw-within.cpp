// expect: exit 0
// [intro.execution]/5, [class.temporary]/4, [except.ctor]/2, /3: an exception leaves the default member initializer: its temporary
// is destroyed on the way, then k
extern "C" int putchar(int);
struct S { int v = 1; S() { putchar('c'); } ~S() { putchar('s'); } };
int thr() { throw 1; }
struct K { ~K() { putchar('k'); } };
struct D { K k; int y = (S(), thr()); };
int main() { try { D d; } catch (int) { putchar('t'); } putchar('\n'); }
