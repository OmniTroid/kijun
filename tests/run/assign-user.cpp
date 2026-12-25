// expect: exit 39
// [class.copy.assign]/1: a user-provided copy assignment operator is called for `a = b`
// ([over.match.oper]/2); self-assignment is observable through `this`; the result is the
// lvalue the operator returns. /12: the implicit copy assignment operator of a class with
// such a member assigns member by member, calling it, also for each element of an array.
extern "C" int putchar(int);
struct S {
  int v;
  S(int x) : v(x) {}
  S(const S& o) : v(o.v) {}
  S& operator=(const S& o) {
    putchar('=');
    if (this == &o) putchar('s');
    v = o.v + 1;
    return *this;
  }
};
struct W { S s; int k; S arr[2]; };
int main() {
  S a(1), b(2);
  a = b;
  a = a;
  S& r = (a = b);
  W w{S(5), 1, {S(0), S(0)}}, x{S(7), 2, {S(1), S(2)}};
  w = x;
  putchar('\n');
  return a.v * 10 + w.s.v + (&r == &a) + w.k - 2 + (w.arr[1].v - 3);
}
