// expect: exit 0
// [namespace.udecl]/14, /16, [class.access.general]/4: a protected B::operator=(int) is accessible at D's
// using-declarator, and access control is applied to the using-declarator, public in D; E's private
// using-declarator is usable in E's members
class B {
public:
  int v = 0;
protected:
  B& operator=(long x) { v = (int)x; return *this; }
};
class D : public B {
public:
  using B::operator=;
  D& operator=(int x) { v = 100 + x; return *this; }
};
class E : public B {
  using B::operator=;
  E& operator=(int) { return *this; }
public:
  void set(long x) { *this = x; }
};
int main() {
  D d;
  d = 5L;
  if (d.v != 5) return 1;
  d = 5;
  if (d.v != 105) return 2;
  E e;
  e.set(7L);
  if (e.v != 7) return 3;
  return 0;
}
