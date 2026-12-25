// expect: ill-formed
// [class.mem.general]/25: a member type named as its class
struct A { struct A; }; int main() { return 0; }
