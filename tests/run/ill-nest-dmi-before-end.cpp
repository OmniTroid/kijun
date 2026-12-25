// expect: ill-formed
// [class.mem.general]/12, policy for CWG 2335: a nested class's default member initializer used before its place
struct A { int a = B{}.x; struct B { int x = 1; }; }; int main() { A a; return a.a; }
