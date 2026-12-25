// expect: ill-formed
// [class.virtual]/17: a deleted function does not override one that is not deleted
struct B { virtual void f(); };
struct D : B { void f() = delete; };
void B::f() {}
int main() { return 0; }
