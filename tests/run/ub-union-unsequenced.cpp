// expect: undefined
// [intro.execution]/10, [class.union.general]/6: two unsequenced assignments create members of one union
union U { int i; int j; }; int main() { U u = {0}; return (u.i = 1) + (u.j = 2); }
