// expect: exit 0
// [dcl.init.aggr]/2, /8: the elements are initialized in increasing subscript order, so a later
// element's constructor may read earlier elements, constructed ([class.cdtor]/1, MODEL.md 9.1): a local
// array, a global array, and an array member of an aggregate; each element's constructor counts the
// elements before it through a pointer to the first.
extern "C" int putchar(int);
struct S { int v; S(const S* first, int i) : v(i == 0 ? 1 : first[i - 1].v + 1) { putchar('0' + v); } };
struct A { int k; S s[2]; };
S g[3] = {S(g, 0), S(g, 1), S(g, 2)};
int main() {
  S l[3] = {S(l, 0), S(l, 1), S(l, 2)};
  A a = {5, {S(a.s, 0), S(a.s, 1)}};
  putchar('\n');
  return g[2].v + l[2].v + a.s[1].v - 8;
}
