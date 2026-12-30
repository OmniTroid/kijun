// expect: not in the reference yet
// [class.union.general]/6's example (S61): an explicit destructor call ends the lifetime of a variant member of class type
// and a placement new-expression ([expr.new], [new.delete.placement]) makes another member of class type active; the
// implementation's <new> and new-expressions are not in the reference yet
#include <new>
extern "C" int putchar(int);
struct M { M() {} ~M() { putchar('m'); } };
struct N { N() { putchar('n'); } ~N() { putchar('~'); } };
union U { M m; N n; U() : m() {} ~U() {} };
int main() { U u; u.m.~M(); new (&u.n) N; u.n.~N(); return 0; }
