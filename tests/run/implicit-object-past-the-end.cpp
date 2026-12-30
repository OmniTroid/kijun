// expect: exit 0
// [expr.add]/4, /5, [expr.static.cast]/12 (S68): the past-the-end pointer of the array implicit object creation created, a
// difference, and a pointer to an element converted to void* and back
int main() {
  int* q = static_cast<int*>(operator new(8));
  q[0] = 1;
  q[1] = 2;
  int* e = q + 2;
  long d = e - q;
  void* v = q + 1;
  int* w = static_cast<int*>(v);
  int r = *w + static_cast<int>(d);
  operator delete(q);
  return r - 4;
}
