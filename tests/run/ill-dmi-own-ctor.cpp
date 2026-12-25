// expect: ill-formed
// [class.mem.general]/12: a default member initializer needs the default constructor of its class
struct S { int b = S().b + 1; }; int main() { S s; return s.b; }
