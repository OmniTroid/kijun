// expect: exit 0
// [dcl.fct.def.default]/6's example: `nontrivial1::nontrivial1() = default;` is not the first declaration, so the default
// constructor is user-provided (/5) and not trivial ([class.default.ctor]/3); value-initialization does not zero the object
// first ([dcl.init.general]/9.1), and default-initialization runs the constructor (S86)
struct trivial {
  trivial() = default;
  trivial(const trivial&) = default;
  trivial& operator=(const trivial&) = default;
  ~trivial() = default;
  int k;
};
struct nontrivial1 {
  nontrivial1();
  int k = 3;
};
nontrivial1::nontrivial1() = default;   // not first declaration
int main() {
  trivial t = trivial();
  nontrivial1 n = nontrivial1();
  nontrivial1 m;
  return t.k + n.k + m.k - 6;
}
