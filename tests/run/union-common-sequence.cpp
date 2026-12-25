// expect: limit
// [class.mem.general]/30: reading the common initial sequence of an inactive struct member of a
// standard-layout union is allowed, which the machine does not model
struct T1 { int a, b; }; struct T2 { int c; double d; }; union U { T1 t1; T2 t2; };
int main() { U u = {{1, 2}}; return u.t2.c; }
