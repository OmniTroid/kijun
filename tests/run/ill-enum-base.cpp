// expect: ill-formed
// [dcl.enum]/2: the enum-base is an integral type
enum E : int* { a }; int main() { return 0; }
