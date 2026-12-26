// expect: ill-formed
// [namespace.udecl]/8, [namespace.udecl]/11: a static member function named twice, D's function of another parameter-type-list hiding nothing
struct A { static int g(int) { return 2; } };
struct D : A { using A::g; using A::g; int g(char) { return 8; } };
int main() { return 0; }
