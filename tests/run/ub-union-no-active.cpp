// expect: undefined
// [class.union.general]/2, [basic.life]/8: a default-initialized union has no active member
union U { int i; float f; }; int main() { U u; return u.i; }
