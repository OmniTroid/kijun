// expect: undefined
// [class.union.general]/5, [basic.life]/8: a compound assignment reads the member, which is not active
union U { int i; float f; }; int main() { U u = {.f = 1.0f}; u.i += 1; return 0; }
