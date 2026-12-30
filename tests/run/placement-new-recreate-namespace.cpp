// expect: exit 1
// [basic.life]/10, /11 for a variable with static storage duration: destroyed and created again in its storage, the new
// object destroyed at termination ([basic.start.term]/1) as the original would be ("cdcd")
#include <new>
extern "C" int putchar(int);
struct S { int v; S() : v(1) { putchar('c'); } ~S() { putchar('d'); } };
S s;
int main() { s.~S(); new (&s) S; return s.v; }
