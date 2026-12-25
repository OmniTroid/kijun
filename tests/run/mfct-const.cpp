// expect: exit 31
// const member functions: the type of `this` is pointer to const ([expr.prim.this]/4);
// const objects call them ([over.match.funcs.general]/4); a non-const one is called for
// a prvalue ([over.match.funcs.general]/5)
struct Box {
  int v;
  int get() const { return v; }
  int twice() const { return get() * 2; }   // a const member function calls another
  int setGet(int x) { v = x; return get(); } // a non-const one calls a const one
  const int* addr() const { return &v; }     // v is const here
};
Box make(int x) { return Box{x}; }
int main() {
  int r = 0;
  const Box b = {4};
  if (b.get() == 4 && b.twice() == 8) r += 1;
  const Box* p = &b;
  if (p->twice() == 8 && *p->addr() == 4) r += 2;
  Box m = {1};
  if (m.setGet(6) == 6 && m.v == 6) r += 4;
  if (make(9).setGet(3) == 3) r += 8;   // the materialized temporary is not const
  const Box& cr = m;
  if (cr.get() == 6) r += 16;
  return r;
}
