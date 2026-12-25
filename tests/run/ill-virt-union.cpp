// expect: ill-formed
// [class.union.general]/4: a union has no virtual functions
union U { virtual int f() { return 1; } int x; };
int main() { return 0; }
