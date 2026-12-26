// expect: ill-formed
// [namespace.udecl]/3: the constructors of a class that is not a base class
struct A { A(int) { } };
struct D { using A::A; };
int main() { return 0; }
