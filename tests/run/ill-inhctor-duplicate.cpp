// expect: ill-formed
// [namespace.udecl]/8: B's constructors named by two using-declarators of D
struct B { B(int) { } };
struct D : B { using B::B; using B::B; };
int main() { D d(1); return 0; }
