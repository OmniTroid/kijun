// expect: exit 3
// [except.handle]/1: a handler of reference to an abstract class is valid, and matches a derived class
// ([except.handle]/3).
struct A { virtual void f() = 0; };
struct D : A { void f() {} };
int main() { try { throw D(); } catch (A&) { return 3; } return 0; }
