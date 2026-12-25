// expect: ill-formed
// [class.base.init]/10: initializing two members of one anonymous union member, variant members of
// the class, initializes more than one non-static data member of that union
struct S { union { int a; char b; }; S() : a(1), b(2) {} };
int main() { S s; return s.a; }
