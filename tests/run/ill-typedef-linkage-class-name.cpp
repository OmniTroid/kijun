// expect: ill-formed
// [class.mem.general]/25: a member typedef name for linkage purposes named as its class
struct S { typedef struct { int a; } S; };
int main() { return 0; }
