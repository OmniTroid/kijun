// expect: exit 0
// [class.member.lookup]/8 (note and the non-virtual part of its example): a static member, an
// enumerator and a nested type of a class found through two of its subobjects are found
// unambiguously; /2: type declarations are replaced by the types they designate, so the
// injected-class-name found through two subobjects is found unambiguously
struct A {
  int a;
  static int s;
  enum { e = 4 };
  typedef int T;
  struct N { int n; };
};
int A::s = 1;
struct B : A { };
struct C : A { };
struct D : B, C { };
void f(D* pd) {
  pd->s++;
  int i = pd->e;
  pd->s += i;
}
int main() {
  D d;
  f(&d);
  D::T t = D::s;
  D::N n;
  n.n = t;
  D::A* pa = static_cast<B*>(&d);
  return n.n + (pa != 0) - 7;
}
