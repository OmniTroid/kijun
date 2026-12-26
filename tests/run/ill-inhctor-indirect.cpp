// expect: ill-formed
// [namespace.udecl]/3: the nested-name-specifier of a using-declarator that names a constructor shall name a direct
// base class
struct A { A(int) { } };
struct B : A { using A::A; };
struct D : B { using A::A; };
int main() { return 0; }
