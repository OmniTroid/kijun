// expect: ill-formed
// [dcl.align]/1: not to an enumeration
enum alignas(8) E { a };
int main() { return 0; }
