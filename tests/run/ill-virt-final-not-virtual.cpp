// expect: ill-formed
// [class.mem.general]/19: `final` too
struct A { int f() final { return 1; } };
int main() { return 0; }
