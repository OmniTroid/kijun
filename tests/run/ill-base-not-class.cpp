// expect: ill-formed
// [class.derived.general]/2: a base-specifier denotes a class
typedef int I; struct D : I { int d; }; int main() { return 0; }
