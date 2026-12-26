// expect: exit 0
// [basic.lookup.argdep]/4: the associated namespaces are the innermost enclosing non-inline
// namespaces of the associated entities and their inline namespace sets: for a class of N::I, N
// (whose f is found) and I; for a class of N, N and I (whose g is found)
namespace N {
  struct B { };
  inline namespace I {
    struct A { };
    int g(B*) { return 2; }
  }
  int f(A) { return 1; }
}
int main() {
  N::A a;
  N::B b;
  return f(a) + g(&b) == 3 ? 0 : 1;
}
