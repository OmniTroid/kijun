// expect: ill-formed
// [class.bit]/3: no pointer to a bit-field, also a member of an anonymous union member
struct S { union { int a : 3; int b; }; };
int main() { int S::* p = &S::a; return 0; }
