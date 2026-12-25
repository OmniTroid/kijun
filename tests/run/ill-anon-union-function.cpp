// expect: ill-formed
// [class.union.anon]/1: no function is declared within an anonymous union
struct S { union { int a; int f() { return a; } }; }; int main() { return 0; }
