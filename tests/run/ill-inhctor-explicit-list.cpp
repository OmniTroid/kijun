// expect: ill-formed
// [over.match.list]/1: copy-list-initialization that selects an inherited explicit constructor
struct B { int v; explicit B(int x) : v(x) { } };
struct D : B { using B::B; };
int main() { D d = {3}; return d.v; }
