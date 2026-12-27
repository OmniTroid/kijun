// expect: ill-formed
// [basic.scope.scope]/6, [dcl.typedef]/1: two typedef declarations of one name for two unnamed classes, two
// distinct types
typedef struct { int a; } T;
typedef struct { int a; } T;
int main() { return 0; }
