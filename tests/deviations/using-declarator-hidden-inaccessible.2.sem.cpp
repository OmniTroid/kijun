// expect: exit 0
// [namespace.udecl]/11, /14: the private B::operator=(int) corresponds, as a member of D, to D::operator=(int),
// so the set the using-declarator names leaves it out, and every declaration it names (B::operator=(long)
// and B's implicitly declared copy and move assignment operators) is accessible
class B {
public:
  int v = 0;
  B& operator=(long x) { v = (int)x; return *this; }
private:
  B& operator=(int) { return *this; }
};
class D : public B {
public:
  using B::operator=;
  D& operator=(int x) { v = 100 + x; return *this; }
};
int main() {
  D d;
  d = 5L;
  if (d.v != 5) return 1;
  d = 5;
  return d.v == 105 ? 0 : 2;
}
