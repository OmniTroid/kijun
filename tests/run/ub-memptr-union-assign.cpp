// expect: undefined: access to a member of a union that is not its active member [basic.life]/8
// [class.union.general]/5: `u.*p = 2` creates no member of the union `U` either
union U { int a; int b; };
int main() { U u; u.a = 1; int U::* p = &U::b; u.*p = 2; return u.b; }
