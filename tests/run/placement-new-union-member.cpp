// expect: exit 0
// [class.union.general]/6's way to change the active member to a class type (S61's later- program, S62): an explicit
// destructor call ends the lifetime of the active member u.m, and a placement new-expression ([expr.new]/19,
// [new.delete.placement]/2) creates an N in the storage of u.n, which becomes the active member ([intro.object]/2,
// [basic.life]/10: u.n names the new object)
#include <new>
extern "C" int putchar(int);
struct M { M() {} ~M() { putchar('m'); } };
struct N { N() { putchar('n'); } ~N() { putchar('~'); } };
union U { M m; N n; U() : m() {} ~U() {} };
int main() { U u; u.m.~M(); new (&u.n) N; u.n.~N(); return 0; }
