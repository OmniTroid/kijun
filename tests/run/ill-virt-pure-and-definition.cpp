// expect: ill-formed
// [class.abstract]/2 (note), [class.mem.general]/1: no declaration has both a pure-specifier and a
// definition
struct A { virtual int f() = 0 { return 1; } };
int main() { return 0; }
