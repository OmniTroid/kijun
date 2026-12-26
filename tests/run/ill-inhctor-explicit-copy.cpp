// expect: ill-formed
// [namespace.udecl]/13, [over.match.copy]/1: an inherited explicit constructor is not a candidate in
// copy-initialization
struct B { int v; explicit B(int x) : v(x) { } };
struct D : B { using B::B; };
int main() { D d = 3; return d.v; }
