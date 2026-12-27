// expect: exit 0
// [class.temporary]/6, /11, [dcl.init.aggr]/5, /11: the reference members of the elements of an array of aggregates
// bound to temporaries: each persists with the array, destroyed in the reverse order of their construction (S44)
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
int main() {
  {
    M a{5};
    T0 x[2]{{M{1}}, {M{2}}};
    T0 y[] = {{M{3}}, M{4}};
    M b{6};
    putchar('|');
    if (x[1].m.v != 2 || y[0].m.v != 3 || sizeof(y) != 2 * sizeof(T0)) return 1;
  }
  putchar('\n');
  return 0;
}
