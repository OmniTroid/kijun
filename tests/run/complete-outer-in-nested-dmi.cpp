// expect: exit 8
// [class.mem.general]/7: a complete-class context of a nested class is one of the enclosing class,
// so the enclosing class is complete in the nested class's default member initializer.
struct S { struct I { int x = sizeof(S); }; int y; int z; };
int main() { S::I i; return i.x; }
