// expect: ill-formed
// [class.union.anon]/1: no nested type is declared within an anonymous union
struct S { union { struct T { int x; } t; int a; }; }; int main() { return 0; }
