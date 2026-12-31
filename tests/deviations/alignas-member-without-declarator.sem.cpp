// expect: ill-formed
// [class.mem.general]/18: the attribute-specifier-seq of a member-declaration shall not appear without a member-declarator-list
struct T { alignas(8) struct S { int v; }; };
int main() { return 0; }
