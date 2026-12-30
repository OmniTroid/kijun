// expect: exit 0
// [basic.life]/1, /6: a placement new-expression into the storage of the active member u.m of class type with no
// destructor call first: m's lifetime ends because its storage is reused by an object not nested within it, and its
// destructor is not implicitly invoked; u.n becomes the active member ([class.union.general]/6)
#include <new>
extern "C" int putchar(int);
struct M { M() {} ~M() { putchar('m'); } };
struct N { N() { putchar('n'); } ~N() { putchar('~'); } };
union U { M m; N n; U() : m() {} ~U() {} };
int main() { U u; new (&u.n) N; u.n.~N(); return 0; }
