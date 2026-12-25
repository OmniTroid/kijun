// expect: ill-formed
// [class.mem.general]/8: an enumerator and a data member of one name
struct A { int X; enum { X }; }; int main() { return 0; }
