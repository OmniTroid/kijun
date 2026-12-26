// expect: exit 0
// [namespace.udecl]/1, footnote: a using-declaration with several using-declarators is a sequence of
// using-declarations with one each
struct B { int x = 1; static int s; typedef long L; };
int B::s = 2;
struct D : B {
  using B::x, B::s, B::L;
  L get() { return x + s; }
};
int main() {
  D d;
  return d.get() == 3 ? 0 : 1;
}
