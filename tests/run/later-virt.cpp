// expect: not in the reference yet
// [class.virtual]: a virtual function
struct A { virtual int f() { return 1; } };
struct B : A { int f() override { return 2; } };
int main() { B b; A& a = b; return a.f(); }
