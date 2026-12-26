// expect: ill-formed
// [over.match.funcs.general]/9: A(const A&), inherited by C through B, is a constructor inherited from A (the class
// whose constructor it is, MODEL.md 7 [I]), A is reference-related to A and A to C: not a candidate
struct A { int a; A() : a(1) { } A(const A&) : a(2) { } A(int x) : a(x) { } };
struct B : A { using A::A; };
struct C : B { using B::B; };
int main() { A a; C c(a); return c.a; }
