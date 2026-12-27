// expect: ill-formed
// [dcl.type.elab]/6, [dcl.typedef]/3: an elaborated-type-specifier whose identifier resolves to the typedef-name
// of an unnamed class, its typedef name for linkage purposes, is ill-formed
typedef struct { int a; } T;
struct T* p = nullptr;
int main() { return 0; }
