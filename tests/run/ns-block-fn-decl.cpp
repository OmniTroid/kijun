// expect: exit 4
// [dcl.meaning.general]/3: a function declared at block scope belongs to the innermost enclosing
// namespace, whose later definition it is ([basic.link]/8); the global q is another function
namespace X {
  int p() { int q(); return q(); }
  int q() { return 4; }
}
int q() { return 5; }
int main() { return X::p(); }
