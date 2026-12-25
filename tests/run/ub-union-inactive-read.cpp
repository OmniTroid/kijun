// expect: undefined
// [class.union.general]/2, [basic.life]/8: reading a member that is not active
union U { int i; float f; }; int main() { U u = {1}; return (int)u.f; }
