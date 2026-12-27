// expect: ill-formed
// [dcl.type.elab]/6: `enum E` where E is the typedef name for linkage purposes of an unnamed enumeration
typedef enum { a } E;
enum E e = a;
int main() { return e; }
