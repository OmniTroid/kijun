// expect: ill-formed
// [except.handle]/1: a handler of an abstract class type.
struct A { virtual void f() = 0; };
int main() { try { } catch (A) { } return 0; }
