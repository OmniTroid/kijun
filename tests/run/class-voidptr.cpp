// expect: exit 31
// [expr.static.cast]/12, [basic.compound]/7: a pointer to void converted to a pointer to a
// pointer-interconvertible object: a standard-layout class and its first member
struct In { int first; int second; };
struct Out { In in; char c; };
int main() {
  int r = 0;
  Out o = {{1, 2}, 'x'};
  void* v = &o;
  In* pi = static_cast<In*>(v);
  int* pf = static_cast<int*>(v);
  if (pi->second == 2 && *pf == 1) r += 1;
  Out* back = static_cast<Out*>(static_cast<void*>(&o.in.first));
  if (back == &o && back->c == 'x') r += 2;
  int* q = static_cast<int*>(static_cast<void*>(&o.in));
  if (q == &o.in.first) r += 4;
  const void* cv = &o.in.second;
  if (*static_cast<const int*>(cv) == 2) r += 8;
  void* e = &o.in.second;
  if (static_cast<int*>(e) == &o.in.second) r += 16;
  return r;
}
