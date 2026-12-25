// expect: ill-formed
// [conv.mem]: no conversion between pointers to members of unrelated classes
struct A { int a; }; struct B { int a; }; int main() { int B::* p = &A::a; return 0; }
