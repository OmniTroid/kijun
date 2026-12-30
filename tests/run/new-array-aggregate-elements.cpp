// expect: exit 10
// [expr.new]/24, [dcl.init.aggr] (S64): elements that are aggregates initialized by nested braced-init-lists and by brace
// elision, the rest copy-initialized from an empty initializer list
struct P { int x, y; };
int main() {
  P* p = new P[3]{{1, 2}, 3};
  int v = p[0].x + p[0].y + p[1].x + p[1].y + p[2].x + p[2].y;
  delete[] p;
  int n = 2;
  P* q = new P[n]{{4}};
  v += q[0].x + q[0].y + q[1].x;
  delete[] q;
  return v;
}
