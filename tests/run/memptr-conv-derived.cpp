// expect: exit 75
// [conv.mem]/2: `&B::x`, of type `int B::*`, converts to `int D::*` for a class D derived from B; the
// result refers to the member in D's instance of B, read and written through `d.*p` and `pd->*p`
// ([expr.mptr.oper]/2, /3), as if indirecting with the B subobject of D
struct B { int w; int x; };
struct D : B { int y; };
int main() {
  int D::* p = &B::x;
  D d{};
  d.*p = 5;
  D* pd = &d;
  pd->*p += 2;
  B& b = d;
  int B::* q = &B::x;
  return d.x * 10 + (&(d.*p) == &(b.*q) ? 5 : 0);
}
