// expect: exit 0
// [intro.object]/13, /16, [expr.add]/4, [expr.sub]/1 (S68): subscripts of a pointer into storage operator new returned for two ints:
// implicit object creation's choice at the first subscript is the maximal array of int that fits, int[2], whose past-the-end
// pointer compares equal to itself and to the pointer to the storage's start plus two
int main() {
  int* q = static_cast<int*>(operator new(8));
  q[0] = 1;
  q[1] = 2;
  int r = q[0] + q[1];
  int* e = q + 2;
  bool b = e == q + 2 && e - q == 2 && e > q;
  operator delete(q);
  return r - 3 + (b ? 0 : 1);
}
