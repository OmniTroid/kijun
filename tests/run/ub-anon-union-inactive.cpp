// expect: undefined
// [class.union.general]/2, [basic.life]/8: a variant member that is not active
struct S { union { int i; float f; }; }; int main() { S s = {{1}}; return (int)s.f; }
