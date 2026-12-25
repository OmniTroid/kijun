// expect: ill-formed
// [conv.mem]/1: only a null pointer constant converts to a pointer to member
struct S { int a; }; int main() { int S::* p = 1; return 0; }
