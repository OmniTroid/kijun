// expect: exit 7
// [dcl.init.list]/4, [dcl.init.aggr]/8: the clauses are evaluated in order
int main() {
  int i = 0;
  int a[3] = {i++, i++, i++};
  int r = 0;
  if (a[0] == 0 && a[1] == 1 && a[2] == 2) r += 1;
  int b[2] = {i, i = 9};
  if (b[0] == 3 && b[1] == 9) r += 2;
  const int k{4};
  switch (4) { case k: r += 4; break; }
  return r;
}
