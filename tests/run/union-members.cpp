// expect: exit 31
// [class.union.general]/4: a union can have member functions and constructors; [class.base.init]/5
union N {
  int i;
  float f;
  N(int x) : i(x) {}
  N(const char*, float y) : f(y) {}
  int get() const { return i; }
  void set(float y) { f = y; }   // (*this).f = y begins f's lifetime
};
union D { int a; char b; D() : b('x') {} };
int main() {
  int r = 0;
  N n(3);
  if (n.get() == 3) r += 1;
  N m("f", 2.5f);
  if (m.f == 2.5f) r += 2;
  m.set(4.0f);
  if (m.f == 4.0f) r += 4;
  D d;
  if (d.b == 'x') r += 8;
  N c = n;
  if (c.i == 3) r += 16;
  return r;
}
