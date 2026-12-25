// expect: exit 121
// [over.call.func]/2: the candidates are the member functions lookup finds, with the object as the
// implied object argument; the arguments decide among f(int), f(double) and f(long, int).
struct X {
  int f(int) { return 1; }
  int f(double) { return 20; }
  int f(long, int) { return 100; }
};
int main() {
  X x;
  X* p = &x;
  return x.f(1) + p->f(2.0f) + x.f(1L, 2) + x.f('a') - 1;
}
