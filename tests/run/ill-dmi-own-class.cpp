// expect: ill-formed
// [class.mem.general]/12 (CWG 2335): a default member initializer needed within the definition of its class
struct S { int a = S{}.a; }; int main() { S s; return s.a; }
