// expect: ill-formed
// [class.mem.general]/25: an enumerator of a member enumeration named as the class
struct A { enum { A }; }; int main() { return 0; }
