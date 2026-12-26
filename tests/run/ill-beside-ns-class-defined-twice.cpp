// expect: ill-formed
// [basic.def.odr]/2, [class.name]/1: a class hidden by a variable is defined again by a class-specifier of
// its name
struct x {};
int x;
struct x {};
int main() { return 0; }
