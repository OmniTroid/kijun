// expect: ill-formed
// [class.mem.general]/1: a pure-specifier is `= 0`, the token 0 as spelled
struct A { virtual int f() = 00; };
int main() { return 0; }
