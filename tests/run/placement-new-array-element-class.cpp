// expect: exit 7
// [intro.object]/2: an object created in the storage of an element of an array of class type, which is not
// potentially-overlapping: the corresponding element, which a[1] then names, destroyed at block exit with the other
// element in the reverse order of construction ([stmt.dcl]/2, [class.dtor]/13; "cdcdd")
#include <new>
extern "C" int putchar(int);
struct S { int v; S() : v(3) { putchar('c'); } S(int x) : v(x) { putchar('c'); } ~S() { putchar('d'); } };
int main() { S a[2]; a[1].~S(); new (&a[1]) S(4); return a[0].v + a[1].v; }
