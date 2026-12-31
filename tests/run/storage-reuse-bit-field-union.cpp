// expect: exit 0
// [basic.life]/2, [class.union.general]/2 (S74; before, not in the reference yet): a float in the storage of a union whose active
// member is a bit-field: the walk reaches the active member, a bit-field, which ends with the union; a U created at &u replaces it
#include <new>
union U { int i; unsigned short b : 4; };
int main() { U u; u.b = 3; float* f = new (&u) float(2); int r = *f > 1 ? 0 : 1; new (&u) U; u.i = 0; return r + u.i; }
