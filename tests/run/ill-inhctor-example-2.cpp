// expect: ill-formed
// [class.inhctor.init]/2, its example: D1 d1(0) selects A(int), inherited through C1 and through C2 from two base
// class subobjects of type A
struct A { A(int) { } };
struct B : A { using A::A; };
struct C1 : B { using B::B; };
struct C2 : B { using B::B; };
struct D1 : C1, C2 { using C1::C1; using C2::C2; };
D1 d1(0);
int main() { return 0; }
