// expect: ill-formed
// [namespace.udecl]/3, [class.qual]/1: using D::D in D names D's constructors, and D is not a direct base class of D
struct D { D(int) { } using D::D; };
int main() { return 0; }
