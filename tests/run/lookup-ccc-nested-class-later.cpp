// expect: exit 4
// [class.mem.general]/7: a nested class declared after a member function body is found in it
struct O { int f() { I i; return i.v; } struct I { int v = 4; }; };
int main() { O o; return o.f(); }
