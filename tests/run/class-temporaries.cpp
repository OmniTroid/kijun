// expect: exit 255
// [expr.ref]/8, [conv.rval], [class.temporary]/6: members of class prvalues, which are
// materialized; a reference to such a member extends the temporary's lifetime
struct In { int v[2]; };
struct Out { int a; In in; };
Out make(int k) { Out o = {k, {{k + 1, k + 2}}}; return o; }
const int& id(const int& x) { return x; }
int count = 0;
Out next() { count++; return make(count); }
int main() {
  int r = 0;
  if (make(1).a == 1 && make(1).in.v[1] == 3) r += 1;
  const int& x = make(5).in.v[0];        // the temporary lives as long as x
  const In& y = make(7).in;
  if (x == 6 && y.v[1] == 9) r += 2;
  if (id(make(3).a) == 3) r += 4;        // until the end of the full-expression
  Out o = next();
  Out p = true ? next() : make(0);       // [expr.cond]/7
  if (o.a == 1 && p.a == 2 && count == 2) r += 8;
  Out q = o;
  const Out& c = q;
  Out t = false ? c : p;                 // an lvalue and a prvalue of the class
  if (t.a == 2 && (true ? o : q).in.v[0] == 2) r += 16;
  Out& lv = true ? o : q;                // [expr.cond]/4: lvalues of the class
  lv.a = 42;
  const Out& cl = false ? c : o;         // one of them const
  if (o.a == 42 && cl.a == 42) r += 32;
  if (Out{3, {{4, 5}}}.in.v[1] == 5 && sizeof(make(0).in) == 8) r += 64;
  In arr[2] = { make(1).in, {} };
  if (arr[0].v[1] == 3 && arr[1].v[0] == 0) r += 128;
  return r;
}
