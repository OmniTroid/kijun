// expect: exit 63
// `this` points to the object of the call; returning *this; `this->m` and `C::m`
// ([expr.prim.this]/1, /4, [expr.prim.id.general]/2)
struct Node {
  int v;
  Node* self() { return this; }
  const Node* cself() const { return this; }
  Node& set(int x) { this->v = x; return *this; }
  Node& inc() { Node::v++; return *this; }
  int viaQualified() { return Node::get() + Node::v; }
  int get() { return v; }
  bool same(const Node& o) const { return this == &o; }
};
int main() {
  int r = 0;
  Node a = {1}, b = {2};
  if (a.self() == &a && b.self() == &b) r += 1;
  const Node& ca = a;
  if (ca.cself() == &a) r += 2;
  a.set(10).inc().inc();
  if (a.v == 12) r += 4;
  if (a.viaQualified() == 24) r += 8;
  if (a.same(a) && !a.same(b)) r += 16;
  Node arr[3] = {{0}, {1}, {2}};
  if (arr[2].self() == arr + 2 && arr[0].self() + 1 == &arr[1]) r += 32;
  return r;
}
