// expect: ill-formed
// [class.mem.general]/18: an anonymous union member has no member-declarator-list either
struct S { alignas(8) union { char c; }; char d; };
int main() { return 0; }
