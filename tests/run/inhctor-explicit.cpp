// expect: exit 0
// [namespace.udecl]/13, [over.match.ctor]/1: an inherited explicit constructor is a candidate in
// direct-initialization and direct-list-initialization
struct B { int v; explicit B(int x) : v(x) { } };
struct D : B { using B::B; };
int main() {
  D a(3);
  D b{4};
  D c = D(5);
  return a.v + b.v + c.v - 12;
}
