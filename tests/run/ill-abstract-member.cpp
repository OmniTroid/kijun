// expect: ill-formed
// [class.mem.general]/20: a non-static data member does not have an abstract class type
struct S { virtual int f() = 0; };
struct T { S s; };
int main() { return 0; }
