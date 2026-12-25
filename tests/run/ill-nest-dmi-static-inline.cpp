// expect: ill-formed
// [class.mem.general]/12, policy for CWG 2335: a nested class's default member initializer used before the enclosing class is complete
struct A { struct B { int x = 1; }; static inline B s{}; }; int main() { return A::s.x; }
