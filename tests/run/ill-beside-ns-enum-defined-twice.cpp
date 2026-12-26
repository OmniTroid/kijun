// expect: ill-formed
// [basic.def.odr]/2: an enumeration hidden by a variable is still the enumeration of its scope, which a
// second enum-specifier of its name defines again
enum x { a };
int x;
enum x { b };
int main() { return 0; }
