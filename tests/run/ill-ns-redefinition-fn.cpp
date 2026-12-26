// expect: ill-formed
// [basic.def.odr]/1, [basic.link]/8: two definitions of one function in two parts of N
namespace N { int f() { return 1; } }
namespace N { int f() { return 2; } }
int main() { return N::f(); }
