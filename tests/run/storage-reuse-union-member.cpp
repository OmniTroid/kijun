// expect: exit 0
// [intro.object]/2, [class.union.general]/6 (S69): a float created in the storage of the active member `u.i` exactly overlays
// that of the member `u.f`, of its type: it is `u.f`, which becomes the active member
#include <new>
union U { int i; float f; };
int main() { U u{1}; new (&u.i) float(2.5f); return u.f > 2 ? 0 : 1; }
