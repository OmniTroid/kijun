// expect: ill-formed
// [class.static.data]/2: an unnamed class, also one with a typedef name for linkage purposes, has no static
// data member
typedef struct { int a; static int s; } T;
int main() { return 0; }
