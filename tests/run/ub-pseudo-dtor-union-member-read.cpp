// expect: undefined: access to a member of a union that has no active member [basic.life]/8
// [basic.life]/8, [class.union.general]/2 (S61): a pseudo-destructor call for the active member of a union leaves it without one
using I = int;
union U { int i; long l; };
int main() { U u; u.i = 1; u.i.~I(); return u.i; }
