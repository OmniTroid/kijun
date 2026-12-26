// expect: ill-formed
// [basic.def.odr]/1: two definitions of one class in two parts of N
namespace N { struct C { }; }
namespace N { struct C { }; }
int main() { return 0; }
