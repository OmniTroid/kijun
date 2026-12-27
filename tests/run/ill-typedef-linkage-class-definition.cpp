// expect: ill-formed
// [dcl.typedef]/3 (note), [basic.scope.scope]/6: a class definition named by the typedef name for linkage
// purposes of an unnamed class
typedef struct { int a; } T;
struct T { int b; };
int main() { return 0; }
