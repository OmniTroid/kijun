// expect: exit 0
// [namespace.udecl]/13, [basic.def.odr]/8: an inherited constructor never used names no constructor, so B(int) needs no
// definition (S89)
struct B { B(int); };
struct D : B { using B::B; };
int main() { return 0; }
