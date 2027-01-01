// expect: ill-formed
// [namespace.udecl]/13, [class.inhctor.init]/1: D d(1) calls the inherited constructor B(int), odr-used and not defined
// ([basic.def.odr]/8, /12)
struct B { B(int); };
struct D : B { using B::B; };
int main() { D d(1); return 0; }
